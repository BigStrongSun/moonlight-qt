#pragma once

#include <QByteArray>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QRandomGenerator>
#include <QSet>
#include <QString>
#include <QVector>
#include <functional>
#include <utility>

// Lives for the process lifetime, including temporary unplug/replug. IDs never
// appear in the user-visible label; values in the model remain the real ID.
class MicrophoneLabels {
public:
    using Generator = std::function<quint32()>;
    explicit MicrophoneLabels(Generator generator = [] { return QRandomGenerator::global()->generate(); })
        : m_generator(std::move(generator)) {}

    QString label(const QByteArray& id) {
        QMutexLocker lock(&m_mutex);
        auto found = m_labels.constFind(id);
        if (found != m_labels.cend()) return *found;
        quint32 candidate = m_generator();
        // Deterministic probing also handles a broken/random generator that
        // keeps producing the same value; never assigns a duplicate label.
        while (m_used.contains(candidate)) ++candidate;
        m_used.insert(candidate);
        const QString result = QStringLiteral("%1").arg(candidate, 8, 16, QLatin1Char('0')).toUpper();
        m_labels.insert(id, result);
        return result;
    }
private:
    QMutex m_mutex;
    QHash<QByteArray, QString> m_labels;
    QSet<quint32> m_used;
    Generator m_generator;
};

inline MicrophoneLabels& processMicrophoneLabels() {
    static MicrophoneLabels labels;
    return labels;
}
