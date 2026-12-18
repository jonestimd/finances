#ifndef ENTITYSTORE_H
#define ENTITYSTORE_H

#include "service/entityservice.h"
#include "ui/model/comboboxmodel.h"
#include "service/model/bulkupdate.h"
#include "service/model/transaction.h"
#include "statusmessagestore.h"
#include "ui/widget/entityview.h"
#include <QHash>
#include <QReadWriteLock>
#include <QWidget>

class DataStore;
typedef std::function<void()> Runnable;

class AbstractEntityStore : public QObject {
    Q_OBJECT

protected:
    static const QString user;
    StatusMessageStore* const messageStore;

    /**
     * @brief doInBackground Perform a task on a background thread and block the UI until it completes.
     * @param source the `QWidget` that triggered the task.  Used for displaying a dialog when an error occurs.
     * @param message description of the task to display to the user.
     */
    void doInBackground(QWidget* source, const QString& message, Runnable task, Runnable onError = nullptr) const;

public:
    AbstractEntityStore(StatusMessageStore* messageStore, QObject* parent = nullptr);

Q_SIGNALS:
    void valuesLoaded(QList<domain_id> ids);
    void valuesAdded(QList<domain_id> ids);
    void valuesUpdated(QList<domain_id> ids);
    void valuesToBeRemoved(QList<domain_id> ids);
};

/**
 * @brief Template for a class that stores database entities (rows).
 * @details The `EntityStore` assumes ownership of the database entities and is responsible
 * for deleting them.
 * @tparam T The class that represents a row in the database table.
 * @tparam Service the class that provides access to the database table.
 * The class must provide the following methods:
 *   - `getAll`: retrieves entities from the database
 *   - `update`: saves changes to the database
 * @tparam GetAllArgs Types for the arguments used to retrieve data for a UI view (usually empty).
 */
template<typename T, class Service, typename... GetAllArgs>
class EntityStore : public AbstractEntityStore {
    mutable QReadWriteLock byIdLock;
    QHash<domain_id, const T*> byId{};
    bool loaded{false};

protected:
    Service* const service;

public:
    EntityStore(Service *service, StatusMessageStore* messageStore)
        : AbstractEntityStore{messageStore}
        , byIdLock(QReadWriteLock::NonRecursive), service{service} {};
    ~EntityStore() {
        qDeleteAll(byId);
        byId.clear();
    }

    const QList<domain_id> ids() const {
        QReadLocker locker(&byIdLock);
        return byId.keys();
    }

    const qsizetype count() const {
        QReadLocker locker(&byIdLock);
        return byId.size();
    }

    const T *value(domain_id id) const {
        QReadLocker locker(&byIdLock);
        return byId.value(id);
    }

    bool contains(domain_id id) const {
        QReadLocker locker(&byIdLock);
        return byId.contains(id);
    }

    void forEachEntry(std::function<void(domain_id, const T*)> func) const {
        QReadLocker locker(&byIdLock);
        for (auto i = byId.cbegin(); i != byId.cend(); i++) func(i.key(), i.value());
    }

    template<class V>
    void appendValues(QList<const V*> &values, QList<domain_id> excludeIds = QList<domain_id>{}) const {
        QReadLocker locker(&byIdLock);
        for (auto i = byId.cbegin(); i != byId.cend(); i++) {
            if (!excludeIds.contains(i.key())) values.append(i.value());
        }
    }

    /**
     * @return Returns `true` if the data is already loaded or `false` if the data is loading in the background.
     */
    bool load(EntityView *view, const QString& statusMessage, GetAllArgs... args, bool reload = false) {
        if (!reload && loaded) return true;
        doInBackground(view->statusBar.parentWidget(), statusMessage, [=, this]() {
            setValues(args..., service->getAll(args...));
            emit valuesLoaded(ids());
        });
        return false;
    }

    /**
     * @brief update Call service to persist changes and update stored entities.
     */
    void update(QWidget *source, const QList<T*> updates, const QList<const T*> adds, const QList<const T*> deletes, const QString& message) {
        doInBackground(source, message, [=, this]() {
            BulkUpdate changes{updates, adds, deletes};
            update(service->update(changes, user), deletes);
            emit valuesLoaded(ids());
        });
    }

    template<class Model>
    void update(QWidget *source, Model *model, const QString message) {
        update(source, model->unsavedChanges(), model->unsavedAdds(), model->unsavedDeletes(), message);
    }

protected:
    /**
     * @brief update Update entities with persisted changes from service.
     * @param updates Added/updated entities.  Replaced entities are deleted.
     * @param deletes Entities that have been removed from database.
     */
    virtual void update(const QList<const T*> &updates, const QList<const T*> deletes = QList<const T*>{}) {
        QWriteLocker locker(&byIdLock);
        QList<domain_id> updateIds, addIds;
        for (auto updated : updates) {
            auto id = updated->id.value();
            auto oldValue = byId.take(id);
            byId[id] = updated;
            if (oldValue) {
                updateIds.append(id);
                delete oldValue;
            } else addIds.append(id);
        }
        locker.unlock();
        if (!updateIds.isEmpty()) emit valuesUpdated(updateIds);
        if (!addIds.isEmpty()) emit valuesAdded(addIds);
        if (!deletes.isEmpty()) {
            auto ids = domain::getIds(deletes);
            emit valuesToBeRemoved(ids);
            locker.relock();
            for (auto entity : deletes) delete byId.take(entity->id.value());
        }
    }

    void removeValues(const QList<domain_id> &ids) {
        QWriteLocker locker(&byIdLock);
        for (auto id : ids) {
            auto oldEntity = byId.take(id);
            if (oldEntity) delete oldEntity;
        }
    }

    /**
     * @brief setValues Add/replace entities in the store.
     * @details Replaced entities are deleted.
     */
    virtual void setValues(GetAllArgs... args, const QHash<domain_id, const T*> values) {
        QWriteLocker locker(&byIdLock);
        for (auto [id, entity] : values.asKeyValueRange()) {
            auto oldEntity = byId.take(id);
            byId.insert(id, entity);
            if (oldEntity) delete oldEntity;
        }
        this->loaded = true;
    }

    template<class Entity>
    static inline optional_id getRelatedId(const Entity* entity, optional_id Entity::* idField) {
        return entity->*idField;
    }

    template<class Entity>
    static inline optional_id getRelatedId(const Entity* entity, domain_id Entity::* idField) {
        return entity->*idField;
    }

    template<class IdType>
    bool updateTransactionCounts(const QList<TransactionChange> changes, IdType Transaction::* txField) {
        QSet<domain_id> updateIds;
        for (auto change : changes) {
            auto oldTx = change.oldTransaction;
            auto newTx = change.newTransaction;
            auto oldTxValue = oldTx ? getRelatedId(oldTx, txField) : optional_id{};
            auto newTxValue = newTx ? getRelatedId(newTx, txField) : optional_id{};
            if (oldTxValue.has_value() && oldTxValue != newTxValue) {
                auto refValue = value(oldTxValue.value());
                refValue->transactions = refValue->transactions - 1;
                updateIds.insert(oldTxValue.value());
            }
            if (newTxValue.has_value() && oldTxValue != newTxValue) {
                auto refValue = value(newTxValue.value());
                refValue->transactions = refValue->transactions + 1;
                updateIds.insert(newTxValue.value());
            }
        }
        return !updateIds.isEmpty();
    }

    template<class IdType>
    bool updateDetailCounts(const QList<DetailChange> changes, IdType TransactionDetail::* detailField) {
        QSet<domain_id> updateIds;
        for (auto change : changes) {
            auto oldDetail = change.oldDetail;
            auto newDetail = change.newDetail;
            auto oldDetailValue = oldDetail ? getRelatedId(oldDetail, detailField) : optional_id{};
            auto newDetailValue = newDetail ? getRelatedId(newDetail, detailField) : optional_id{};
            if (oldDetailValue.has_value() && newDetailValue != oldDetailValue) {
                auto refValue = value(oldDetailValue.value());
                refValue->details = refValue->details - 1;
                updateIds.insert(oldDetailValue.value());
            }
            if (newDetailValue.has_value() && newDetailValue != oldDetailValue) {
                auto refValue = value(newDetailValue.value());
                refValue->details = refValue->details + 1;
                updateIds.insert(newDetailValue.value());
            }
        }
        return !updateIds.isEmpty();
    }
};

template<typename T, class Service>
requires requires(class Dao) {
    std::is_base_of_v<NamedEntityService<T, Dao>, Service>;
}
class NamedEntityStore : public EntityStore<T, Service> {
public:
    NamedEntityStore(Service *service, StatusMessageStore* messageStore)
        : EntityStore<T, Service>{service, messageStore} {}

    ComboBoxModel* newComboBoxModel() const {
        QList<const NamedEntity*> options;
        this->forEachEntry([&](domain_id id, const T* entity) { options.append(entity); });
        return new ComboBoxModel(options, NamedEntity::getName);
    }

    ComboBoxModel* newComboBoxModel(std::function<void(const QString&)> createValue) const {
        QList<const NamedEntity*> options;
        this->forEachEntry([&](domain_id id, const T* entity) { options.append(entity); });
        return new ComboBoxModel(options, NamedEntity::getName, createValue);
    }

    void addEntity(const QString& title, const QString& name, std::function<void(const NamedEntity*)> callback) {
        this->doInBackground(qApp->activeWindow(), this->tr("Saving %1...").arg(title), [=, this]() {
            auto entity = this->service->add(name, AbstractEntityStore::user);
            this->update(QList{entity});
            QMetaObject::invokeMethod(this, callback, Qt::QueuedConnection, entity);
        }, [=, this]() {
            QMetaObject::invokeMethod(this, callback, Qt::QueuedConnection, nullptr);
        });
    }
};

#endif // ENTITYSTORE_H
