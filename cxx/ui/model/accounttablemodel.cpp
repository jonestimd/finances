#include "accounttablemodel.h"

#include "amountcolumnadapter.h"
#include "columnadapter.h"
#include "enumcolumnadapter.h"
#include "numbercolumnadapter.h"
#include "formats.h"
#include "relationcolumnadapter.h"
#include "../validation/required.h"
#include "../validation/trimmed.h"
#include "../validation/unique.h"
#include "service/model/accounttype.h"

#define COMPANY_COLUMN 1
#define NAME_COLUMN 2

namespace accounttablemodel {
    class AccountValidatorFactory : public UniqueValidatorFactory {
    public:
        AccountValidatorFactory() : UniqueValidatorFactory{NAME_COLUMN} {}

    protected:
        virtual QStringList rowValues(const QString value, const QModelIndex &index) const override {
            auto values = UniqueValidatorFactory::rowValues(value, index);
            values.append(index.siblingAtColumn(COMPANY_COLUMN).data().toString());
            return values;
        }

        virtual bool isValidated(int columnIndex) const override {
            return UniqueValidatorFactory::isValidated(columnIndex) || columnIndex == COMPANY_COLUMN;
        }
    };

    class BalanceColumnAdapter : public AmountColumnAdapter<Account, QDecNumber> {
    public:
        BalanceColumnAdapter(QString title) : AmountColumnAdapter{title, &Account::balance, moneyFormat, false} {}

        virtual QVariant value(const Account *row, const QModelIndex &index, const QVariant current, int role) const override {
            auto value = AmountColumnAdapter::value(row, index, current, role);
            if (role == Qt::DisplayRole) return value.toString().prepend(row->currency);
            return value;
        }
    };
}

using namespace accounttablemodel;

AccountTableModel::AccountTableModel(AccountStore *store, ComboBoxModel::CreateValue addCompany)
    : PodTableModel<Account, AccountStore>{
        store,
        QList<ColumnAdapter<Account>*>{
            new FieldColumnAdapter<Account, bool>(tr("Closed"), &Account::closed),
            new RelationColumnAdapter<Account, Company, CompanyStore, optional_id>(tr("Company"), &Account::companyId, &store->companyStore, addCompany),
            new FieldColumnAdapter<Account, QString>(tr("Name"), &Account::name, true, new AccountValidatorFactory()),
            new EnumColumnAdapter<Account, AccountType>(tr("Type"), &Account::type, &AccountType::values, requiredValidatorFactory, true, &AccountType::isCompatible),
            new FieldColumnAdapter<Account, QString>(tr("Description"), &Account::description, true, trimmedValidatorFactory),
            new FieldColumnAdapter<Account, QString>(tr("Number"), &Account::accountNumber, true, trimmedValidatorFactory),
            new NumberColumnAdapter<Account, int>(tr("Transactions"), &Account::transactions),
            new BalanceColumnAdapter(tr("Balance")),
        },
    }
{}

void AccountTableModel::companiesLoaded(const QList<domain_id> companyIds) {
    // remove pending changes referencing a deleted company
    for (auto [parentIndex, children] : newRows.asKeyValueRange()) {
        for (qsizetype i = 0; i < children.length(); i++) {
            auto account = children.at(i);
            if (account->companyId.has_value() && !companyIds.contains(account->companyId.value())) {
                setData(index(rootIds.length() + i, COMPANY_COLUMN, parentIndex), QVariant{}, Qt::EditRole);
            }
        }
    }
    for (auto [index, value] : changes.asKeyValueRange()) {
        if (index.column() == COMPANY_COLUMN && !companyIds.contains(value.toLongLong())) {
            undoChange(index);
        }
    }
}
