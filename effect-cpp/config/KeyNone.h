// "key1_<action>=none" in kwinrc takes the default key away from an action. A key field cannot show that: it is empty
// for "none" as well as for "use the default", and saving it writes "" (which brings the default key back). So the page
// remembers which fields were "none" when it saved, and writes "none" back for the ones that are still empty.
#pragma once

#include <KConfigSkeleton>
#include <QKeySequence>
#include <QList>
#include <QString>
#include <QVariant>

namespace KeyNone {

// "none" read into a key field gives a sequence of one unknown key: isEmpty() is false, the text is ""
inline bool blank(const QKeySequence &keys)
{
    return keys.toString(QKeySequence::PortableText).isEmpty();
}

inline bool isNone(const KConfigSkeletonItem *item)
{
    return item && item->property().toString().trimmed().compare(QStringLiteral("none"), Qt::CaseInsensitive) == 0;
}

// call before the page writes its fields: the items still hold what the file had
// (`emptyItems`: the items of the key fields that are empty now)
inline QList<KConfigSkeletonItem *> unboundBeforeSave(const QList<KConfigSkeletonItem *> &emptyItems)
{
    QList<KConfigSkeletonItem *> result;
    for (KConfigSkeletonItem *item : emptyItems) {
        if (isNone(item)) {
            result << item;
        }
    }
    return result;
}

// call after it: puts "none" back where the field was "none" and is still empty. Returns true if it changed anything.
inline bool restoreNone(const QList<KConfigSkeletonItem *> &items, KCoreConfigSkeleton *skeleton)
{
    if (items.isEmpty()) {
        return false;
    }
    for (KConfigSkeletonItem *item : items) {
        item->setProperty(QStringLiteral("none"));
    }
    skeleton->save();
    return true;
}

}
