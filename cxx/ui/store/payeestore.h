#ifndef PAYEESTORE_H
#define PAYEESTORE_H

#include "service/payeeservice.h"
#include "entitystore.h"

class PayeeStore : public NamedEntityStore<Payee, PayeeService> {
    Q_OBJECT

    const DataStore* dataStore;

public:
    PayeeStore(PayeeService *service, DataStore* dataStore);

    void mergePayees(QWidget *source, const Payee *payee, domain_id destinationId);

public slots:
    void transactionsUpdated(const QHash<domain_id, TransactionChange> changes);
};

#endif // PAYEESTORE_H
