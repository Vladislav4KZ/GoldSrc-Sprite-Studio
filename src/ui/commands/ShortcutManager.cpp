#include "ShortcutManager.h"
#include "../../localization/TranslationManager.h"

#include <QSettings>

namespace gss {

ShortcutManager::ShortcutManager(QObject* parent)
    : QObject(parent) {}

void ShortcutManager::registerAction(const QString& id,
                                     const QString& categoryKey,
                                     const QString& labelKey,
                                     const QKeySequence& defaultShortcut,
                                     QAction* action) {
    CommandEntry entry;
    entry.id = id;
    entry.categoryKey = categoryKey;
    entry.labelKey = labelKey;
    entry.defaultShortcut = defaultShortcut;
    entry.currentShortcut = defaultShortcut;
    entry.action = action;

    if (action) {
        action->setShortcut(defaultShortcut);
    }

    m_indexById.insert(id, m_entries.size());
    m_entries.push_back(entry);
}

void ShortcutManager::loadFromSettings() {
    QSettings settings;
    settings.beginGroup(QStringLiteral("shortcuts"));
    for (auto& entry : m_entries) {
        if (settings.contains(entry.id)) {
            entry.currentShortcut = QKeySequence(settings.value(entry.id).toString());
        } else {
            entry.currentShortcut = entry.defaultShortcut;
        }
        if (entry.action) {
            entry.action->setShortcut(entry.currentShortcut);
        }
    }
    settings.endGroup();
    emit shortcutsChanged();
}

void ShortcutManager::saveToSettings() const {
    QSettings settings;
    settings.beginGroup(QStringLiteral("shortcuts"));
    for (const auto& entry : m_entries) {
        if (entry.currentShortcut == entry.defaultShortcut) {
            settings.remove(entry.id);
        } else {
            settings.setValue(entry.id, entry.currentShortcut.toString(QKeySequence::PortableText));
        }
    }
    settings.endGroup();
}

bool ShortcutManager::setShortcut(const QString& id, const QKeySequence& seq) {
    auto it = m_indexById.constFind(id);
    if (it == m_indexById.constEnd()) return false;
    auto& entry = m_entries[it.value()];
    entry.currentShortcut = seq;
    if (entry.action) {
        entry.action->setShortcut(seq);
    }
    saveToSettings();
    emit shortcutsChanged();
    return true;
}

void ShortcutManager::resetAllToDefaults() {
    for (auto& entry : m_entries) {
        entry.currentShortcut = entry.defaultShortcut;
        if (entry.action) {
            entry.action->setShortcut(entry.currentShortcut);
        }
    }
    saveToSettings();
    emit shortcutsChanged();
}

QString ShortcutManager::findConflict(const QString& excludeId, const QKeySequence& seq) const {
    if (seq.isEmpty()) return QString();
    for (const auto& entry : m_entries) {
        if (entry.id == excludeId) continue;
        if (!entry.currentShortcut.isEmpty() && entry.currentShortcut == seq) {
            return entry.id;
        }
    }
    return QString();
}

void ShortcutManager::retranslateActions() {
    for (const auto& entry : m_entries) {
        if (entry.action && !entry.labelKey.isEmpty()) {
            entry.action->setText(trKey(entry.labelKey));
        }
    }
}

} // namespace gss
