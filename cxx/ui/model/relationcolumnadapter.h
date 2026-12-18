#ifndef RELATIONCOLUMNADAPTER_H
#define RELATIONCOLUMNADAPTER_H

#include "columnadapter.h"
#include "service/model/basedomain.h"
#include "ui/store/entitystore.h"
#include "ui/widget/appwindow.h"
#include "ui/widget/entityview.h"
#include <QVariant>

template<class T, NameAndId V, class Store, class IdValue = QVariant, bool createValue = false>
    requires requires(class Service) {
        std::is_base_of_v<NamedEntityStore<V, Service>, Store>;
    }
class RelationColumnAdapter : public FieldColumnAdapter<T, IdValue> {
    Store* const store;

public:
    RelationColumnAdapter(const QString &title, IdValue T::*field, Store *store, ValidatorFactory *validatorFactory = nullptr)
        : FieldColumnAdapter<T, IdValue>(title, field, true, validatorFactory)
        , store{store} {}

    /**
     * @param current pointer to new related entity if cell has been modified
     */
    virtual QVariant value(const T *row, const QModelIndex &index, const QVariant current, int role) const override {
        // value is the ID of the related entity
        QVariant value = FieldColumnAdapter<T, IdValue>::value(row, index, getId(current), role);
        if (role == finances::SortRole && value.isNull()) return "";
        if (role == Qt::DisplayRole || role == finances::SortRole) {
            if (current.isValid() && current.isNull()) return "";
            if (value.isValid() && store->contains(value.toLongLong())) {
                return store->value(value.toLongLong())->name;
            }
        }
        if (role == Qt::EditRole) {
            if (current.isValid()) return current;
            const NamedEntity *v = store->value(value.toLongLong());
            return QVariant::fromValue(v);
        }
        if (role == finances::OptionsRole) {
            if constexpr (createValue) {
                auto appWindow = qobject_cast<AppWindow*>(qApp->activeWindow());
                if (appWindow) {
                    return QVariant::fromValue(store->newComboBoxModel([=, this](const QString& name) {
                        store->addEntity(this->title, name, appWindow->newRelationCallback(index));
                    }));
                }
            }
            return QVariant::fromValue(store->newComboBoxModel());
        }
        return value;
    }

    virtual QVariant getId(const QVariant &row) const {
        auto entity = row.value<const NamedEntity*>();
        return entity ? entity->id.value() : QVariant{};
    }

    virtual bool isEqual(const QVariant &value1, const QVariant &value2) const override {
        auto e1 = value1.value<const NamedEntity*>(), e2 = value2.value<const NamedEntity*>();
        if (e1) return e2 && FieldColumnAdapter<T, IdValue>::isEqual(e1->id.value(), e2->id.value());
        return !e2;
    }

    virtual void setValue(T *row, QVariant value) const override {
        auto entity = value.value<const NamedEntity*>();
        FieldColumnAdapter<T, IdValue>::setValue(row, entity ? entity->id.value() : QVariant{});
    }
};

#endif // RELATIONCOLUMNADAPTER_H
