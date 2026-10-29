#ifndef COMPANYSTORE_H
#define COMPANYSTORE_H

#include "entitystore.h"
#include "service/servicecontext.h"

class AccountStore;

class CompanyStore : public EntityStore<Company, CompanyService> {
    friend AccountStore;

public:
    CompanyStore(CompanyService *service, StatusMessageStore* messageStore);

    void addCompany(QWidget *source, const char *callback, const QString &name);
    using EntityStore::load;

private:
    void load();
};

#endif // COMPANYSTORE_H
