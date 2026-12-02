#include "accountswindow.h"
#include "filemenu.h"
#include "helpmenu.h"
#include "settings.h"
#include "ui/titles.h"
#include "ui/uicontext.h"
#include "ui/widget/dialog.h"

#include <QMenuBar>

#define SETTINGS_GROUP "accounts"

using namespace finances;

inline ComboBoxModel::CreateValue bindAddCompany(UiContext* context, AccountsWindow* window) {
    // return std::bind_front(&CompanyStore::addEntity, companyStore, window, "newCompany");
    return [=](const QString& name) {
        auto companyStore = &context->dataStore->accountStore->companyStore;
        companyStore->addEntity(QObject::tr("company"), name, [=](const Company* company) {
            window->newCompany(company);
        });
    };
}

AccountsWindow::AccountsWindow(UiContext *context)
    : EntityWindow{
        tr(ACCOUNT_TITLE),
        new AccountTableModel(context->dataStore->accountStore, bindAddCompany(context, this)),
        new QTableView(),
        &context->dataStore->messageStore
    }
    , context{context}
    , dataStore{context->dataStore}
    , showAccount{iconAction(FontIcon::Table, tr("Transactions"), tr("alt+t", "transactions"), this, SLOT(showTransactions()), false)}
{
    entityView.addActions({
        iconAction(FontIcon::AccountBalance, tr("Companies"), tr("alt+c", "companies"), this, SLOT(showCompanies())),
        context->payeesAction(),
        context->categoriesAction(),
        context->groupsAction(),
        context->securitiesAction(),
        context->accountSecuritiesAction(),
        showAccount,
    });
    QMenuBar *menuBar = new QMenuBar();
    menuBar->addMenu(new FileMenu{this, context});
    menuBar->addMenu(new HelpMenu{this});
    QHBoxLayout *layout = new QHBoxLayout();
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(menuBar, 0, Qt::AlignCenter);
    layout->addWidget(finances::separator());
    layout->addWidget(&entityView.toolbar, 1);
    QFrame *frame = new QFrame();
    frame->setFrameStyle(QFrame::Panel | QFrame::Raised);
    frame->setLineWidth(2);
    frame->setLayout(layout);
    setMenuWidget(frame);

    setWindowTitle(tr("%1 - Accounts[*]").arg(dataStore->connectionName()));

    auto companyStore = &dataStore->accountStore->companyStore;
    connect(dataStore->accountStore, SIGNAL(valuesLoaded(QList<domain_id>)), this, SLOT(setAccounts(QList<domain_id>)));
    connect(companyStore, SIGNAL(valuesLoaded(QList<domain_id>)), this, SLOT(setCompanies(QList<domain_id>)));
    connect(entityView.itemView->selectionModel(), SIGNAL(currentChanged(QModelIndex,QModelIndex)), this, SLOT(selectionChanged()));


    if (dataStore->accountStore->load(&entityView)) {
        model()->setRows(dataStore->accountStore->ids());
        model()->companiesLoaded(dataStore->accountStore->companyStore.ids());
    }

    setProperty(SETTINGS_GROUP_PROP, SETTINGS_GROUP);
    settings::restoreWindowState(SETTINGS_GROUP, this, QSize{800, 600}, &entityView);
}

AccountsWindow::~AccountsWindow() {
    delete model();
    if (companiesDialog) delete companiesDialog;
}

void AccountsWindow::loadData() {
    if (dialog::confirmDiscardChanges(this, model())) dataStore->accountStore->load(&entityView, true);
}

void AccountsWindow::saveData() {
    dataStore->accountStore->update(this, model());
}

void AccountsWindow::setCompanies(const QList<domain_id> companyIds) {
    model()->companiesLoaded(companyIds);
}

void AccountsWindow::setAccounts(const QList<domain_id> accountIds) {
    model()->setRows(accountIds);
}

void AccountsWindow::showCompanies() {
    if (!companiesDialog) {
        companiesDialog = new CompaniesWindow(this, dataStore);
        companiesDialog->setWindowModality(Qt::WindowModal);
    }
    companiesDialog->show();
}

void AccountsWindow::showTransactions() {
    if (entityView.selectedIndex().isValid()) {
        auto accountId = model()->getRow(entityView.selectedIndex())->id.value();
        context->showTransactions(accountId, frameGeometry());
    }
}

void AccountsWindow::selectionChanged() {
    showAccount->setEnabled(entityView.selectedIndex().isValid());
}

void AccountsWindow::newCompany(const Company *company) {
    if (company) {
        auto index = entityView.selectedIndex();
        model()->setData(index, QVariant::fromValue(static_cast<const NamedEntity*>(company)), Qt::EditRole);
        auto sortIndex = entityView.sortModel->mapFromSource(index);
        entityView.selectIndex(sortIndex);
    }
    entityView.itemView->setFocus(Qt::ActiveWindowFocusReason);
}
