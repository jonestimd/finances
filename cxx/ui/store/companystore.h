#ifndef COMPANYSTORE_H
#define COMPANYSTORE_H

#include "entitystore.h"
#include "service/servicecontext.h"

class AccountStore;

class CompanyStore : public NamedEntityStore<Company, CompanyService> {
    friend AccountStore;

public:
    CompanyStore(CompanyService *service, StatusMessageStore* messageStore);

    using EntityStore::load;

private:
    void load();
};

#endif // COMPANYSTORE_H
