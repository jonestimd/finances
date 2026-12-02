#include "companystore.h"

CompanyStore::CompanyStore(CompanyService *service, StatusMessageStore* messageStore)
    : NamedEntityStore{service, messageStore} {}

void CompanyStore::load() {
    setValues(service->getAll());
}
