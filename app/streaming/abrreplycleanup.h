#pragma once

#include <QCoreApplication>
#include <QEvent>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>

// The SDL loop manually pumps Qt. Restrict deferred deletes to completed ABR
// replies; unrelated UI objects must retain the outer event loop semantics.
inline void drainCompletedAbrReplies(QObject *owner)
{
    if (!owner) return;
    const auto rawReplies = owner->findChildren<QNetworkReply*>();
    QList<QPointer<QNetworkReply>> replies;
    replies.reserve(rawReplies.size());
    for (QNetworkReply *reply : rawReplies) replies.append(reply);
    for (const QPointer<QNetworkReply> &reply : replies) {
        if (reply && reply->isFinished())
            QCoreApplication::sendPostedEvents(reply.data(), QEvent::DeferredDelete);
    }
}
