#ifndef BASEDOMAIN_H
#define BASEDOMAIN_H

#include "QDecNumber.hh"
#include <QDateTime>
#include <QSqlRecord>
#include <QVariant>

typedef qlonglong domain_id;
typedef std::optional<domain_id> optional_id;

#define SHARE_DECIMALS 6
#define SHARES_PRECISION "6"

namespace domain {
    template<class T>
    QList<T*> copy(const QList<const T*> entities) {
        QList<T*> copies;
        for (const T* entity : entities) copies.append(new T(*entity));
        return copies;
    }

    template<class T>
    QHash<domain_id, const T*> byId(const QList<const T*> entities) {
        QHash<domain_id, const T*> byId;
        for (auto entity : entities) byId.insert(entity->id.value(), entity);
        return byId;
    }

    template<class T>
    QList<domain_id> getIds(const QList<T*> entities) {
        QList<domain_id> ids{};
        for (auto entity : entities) ids.append(entity->id.value());
        return ids;
    }

    template<class T, class V, V T::*field>
    QList<V> getValues(const QList<const T*> entities) {
        QList<V> values;
        for (auto entity : entities) values.append(entity->*field);
        return values;
    }

    QString toString(const optional_id& id);
}

class BaseDomain {
public:
    optional_id id{};
    qlonglong version{0};
    QString changeUser{};
    QDateTime changeDate{};

    BaseDomain();
    BaseDomain(const QSqlRecord &record);
};

class NamedEntity : public BaseDomain {
public:
    QString name;

    NamedEntity() = default;
    NamedEntity(const QSqlRecord &record, const char *nameColumn = "name");
    NamedEntity(const QString &name);

    static QString getName(const NamedEntity *entity);
};

Q_DECLARE_METATYPE(const NamedEntity*)
// static const int namedEntityTypeId = qRegisterMetaType<NamedEntity>();

class Category;

class TransactionType : public NamedEntity {
public:
    const bool transfer;

    TransactionType(bool transfer);
    TransactionType(bool transfer, const QString& name);
    TransactionType(bool transfer, const QSqlRecord &record, const char *nameColumn = "name");

    static QVariant getId(const QVariant& value);
    static const TransactionType *get(const QVariant &value);
    static const Category *getCategory(const QVariant &value);
};

Q_DECLARE_METATYPE(const TransactionType*)

struct TransactionTypeId {
    const bool transfer;
    const optional_id id;

    TransactionTypeId(bool transfer = false, const optional_id& id = {});
    TransactionTypeId(const TransactionType &tt);
    TransactionTypeId(const TransactionType *tt);
};

Q_DECLARE_METATYPE(const TransactionTypeId)

struct EnumValue : QObject {
    const char *code;
    const QString name;

    EnumValue(const char *code, const QString name);

    static bool less(const EnumValue *, const EnumValue *);
};

Q_DECLARE_METATYPE(const EnumValue*)

template<typename T>
concept NameAndId = std::is_base_of<NamedEntity, T>::value;

#endif // BASEDOMAIN_H
