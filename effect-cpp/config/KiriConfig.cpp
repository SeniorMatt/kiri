// Kiri's settings page: KWin's generic script page (config.ui + main.xml on kwinrc [Script-kiri]) with a reset
// button next to every setting and a "Reset page" button on every tab. Resetting only changes the widgets;
// Apply or OK saves, like any other change.
#include <KCModule>
#include <KConfigDialogManager>
#include <KConfigGroup>
#include <KConfigLoader>
#include <KGlobalAccel>
#include <KGlobalShortcutInfo>
#include <KPluginFactory>
#include <KSharedConfig>

#include <QColor>
#include <QCheckBox>
#include <QComboBox>
#include <QDBusConnection>
#include <QFontDatabase>
#include <QDBusInterface>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <algorithm>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QProcess>
#include <QTemporaryFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMetaProperty>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSet>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QTimer>
#include <QTabBar>
#include <QTabWidget>
#include <QToolButton>
#include <QUiLoader>
#include <QVBoxLayout>

#include <cmath>

#include "ReconfigureEffects.h"
#include "SettingsBackup.h"

namespace
{

// the value a widget holds, the way KConfigDialogManager reads it
struct Prop
{
    QByteArray name;
    QMetaMethod notify;
};

Prop propertyOf(QWidget *w)
{
    Prop p;
    QByteArray name = w->property("kcfg_property").toByteArray();
    if (name.isEmpty()) {
        if (qobject_cast<QPlainTextEdit *>(w)) {
            name = "plainText";
        } else if (w->inherits("QComboBox")) {
            name = "currentIndex";
        } else {
            for (const QMetaObject *m = w->metaObject(); m && name.isEmpty(); m = m->superClass()) {
                name = KConfigDialogManager::propertyMap()->value(QString::fromLatin1(m->className()));
            }
        }
    }
    if (name.isEmpty()) {
        const QMetaProperty user = w->metaObject()->userProperty();
        if (user.isValid()) {
            name = user.name();
        }
    }
    p.name = name;
    if (qobject_cast<QPlainTextEdit *>(w)) {
        p.notify = w->metaObject()->method(w->metaObject()->indexOfSignal("textChanged()"));
        return p;
    }
    QByteArray sig = w->property("kcfg_propertyNotify").toByteArray();
    if (sig.size() > 1) {
        sig = sig.mid(1); // SIGNAL() prefixes the code digit
        p.notify = w->metaObject()->method(w->metaObject()->indexOfSignal(QMetaObject::normalizedSignature(sig.constData())));
    }
    if (!p.notify.isValid()) {
        const int index = w->metaObject()->indexOfProperty(name.constData());
        if (index >= 0) {
            p.notify = w->metaObject()->property(index).notifySignal();
        }
    }
    return p;
}

// the layout (the given one or one nested in it) that holds the widget
QLayout *layoutOf(QLayout *root, QWidget *w)
{
    if (!root) {
        return nullptr;
    }
    if (root->indexOf(w) >= 0) {
        return root;
    }
    for (int i = 0; i < root->count(); ++i) {
        if (QLayout *found = layoutOf(root->itemAt(i)->layout(), w)) {
            return found;
        }
    }
    return nullptr;
}

// is the widget's value the default? Types differ (colour or key sequence widget, text in the file)
bool sameValue(QVariant value, QVariant def)
{
    if (value.metaType().id() == QMetaType::QKeySequence) {
        return value.value<QKeySequence>().toString(QKeySequence::PortableText) == def.toString();
    }
    if (value.metaType().id() == QMetaType::QColor) {
        return value.value<QColor>() == QColor(def.toString());
    }
    if (value.metaType().id() == QMetaType::Double) {
        return std::abs(value.toDouble() - def.toDouble()) < 1e-9;
    }
    if (def.metaType() != value.metaType() && !def.convert(value.metaType())) {
        return false;
    }
    return value == def;
}

} // namespace

class KiriConfig : public KCModule
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.kde.kiri.Settings")

public:
    KiriConfig(const QString &pluginId, const QString &action, QWidget *parent)
        : KCModule(parent, KPluginMetaData())
        , m_id(pluginId)
    {
        createUi();
        // lets the hotkey overlay show an action in a settings window that is open already
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (bus.registerService(QStringLiteral("org.kde.kiri.Settings"))) {
            m_ownsService = true;
            bus.registerObject(QStringLiteral("/Settings"), this, QDBusConnection::ExportScriptableSlots);
        }
        if (!action.isEmpty()) {
            // after the window is shown, so the scroll area knows its size
            QTimer::singleShot(0, this, [this, action] {
                selectShortcut(action);
            });
        }
    }

    void load() override
    {
        KCModule::load();
        refreshAll();
        refreshKeyHints();
    }

    void save() override
    {
        KCModule::save();
        // KConfigLoader sends no change notification: tell the effects, or they keep the old values until KWin restarts
        ReconfigureEffects::send();
        // a reset to the defaults can leave the group empty: that is deliberate, so install.sh must not bring the old settings back
        auto rc = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
        rc->reparseConfiguration();
        if (rc->group(QStringLiteral("Script-") + m_id).keyList().isEmpty()) {
            SettingsBackup::clear();
        } else {
            SettingsBackup::sync();
        }
    }

    void defaults() override
    {
        KCModule::defaults();
        refreshAll();
    }

    ~KiriConfig() override
    {
        // System Settings keeps running after the page is closed: the next page takes the name over
        if (m_ownsService) {
            QDBusConnection::sessionBus().unregisterObject(QStringLiteral("/Settings"));
            QDBusConnection::sessionBus().unregisterService(QStringLiteral("org.kde.kiri.Settings"));
        }
    }

public Q_SLOTS:
    Q_SCRIPTABLE void showShortcut(const QString &action)
    {
        static const QRegularExpression actionName(QStringLiteral("^[a-z0-9-]+$"));
        if (actionName.match(action).hasMatch()) {
            selectShortcut(action);
        }
    }

private Q_SLOTS:
    void keyChanged()
    {
        for (int i = 0; i < m_keyRows.size(); ++i) {
            if (sender() == m_keyRows[i].field[0] || sender() == m_keyRows[i].field[1]) {
                refreshKeyRow(i);
            }
        }
    }

    // a widget changed: show or hide its reset button and update its page button
    void refresh()
    {
        const auto it = m_unitOf.constFind(sender());
        if (it == m_unitOf.constEnd()) {
            return;
        }
        refreshUnit(*it);
        refreshPage(m_units[*it].page);
    }

private:
    // the widgets one reset button looks after: one setting, or a row of shortcuts, or a group of radio buttons
    struct Unit
    {
        QList<QWidget *> widgets;
        QToolButton *button = nullptr;
        int page = 0;
    };
    struct Setting
    {
        Prop prop;
        KConfigSkeletonItem *item = nullptr;
    };

    void createUi()
    {
        auto *layout = new QVBoxLayout(widget());
        auto fail = [&](const QString &text) { layout->addWidget(new QLabel(text)); };

        const QString root = QStandardPaths::locate(QStandardPaths::GenericDataLocation, QStringLiteral("kwin/scripts/") + m_id, QStandardPaths::LocateDirectory);
        if (root.isEmpty()) {
            return fail(tr("Could not locate the Kiri package"));
        }
        QFile xml(root + QStringLiteral("/contents/config/main.xml"));
        QFile ui(root + QStringLiteral("/contents/ui/config.ui"));
        const QString missing = !xml.exists() ? xml.fileName() : !ui.open(QFile::ReadOnly) ? ui.fileName() : QString();
        if (!missing.isEmpty()) {
            // the usual cause: Kiri was installed from GitHub's "Source code" download or a git clone, which is not built
            return fail(tr("Could not read %1\n\nThis happens when Kiri is installed from the source code instead of a release.\n"
                           "Install kiri_<version>.tar.gz from https://github.com/SeniorMatt/kiri/releases with ./install.sh.")
                            .arg(missing));
        }

        KConfigGroup group = KSharedConfig::openConfig(QStringLiteral("kwinrc"))->group(QStringLiteral("Script-") + m_id);
        m_loader = new KConfigLoader(group, &xml, this);
        auto *loader = new QUiLoader(this);
        QWidget *form = loader->load(&ui, widget());
        if (!form) {
            return fail(tr("Error loading the settings page: %1").arg(loader->errorString()));
        }
        layout->addWidget(form);
        addConfig(m_loader, form);
        addResetButtons(form);
        addImportButton(form);
        addShortcutHints(form);
        addOverlayControls(form);
    }

    // The hotkey overlay's check boxes (the last column of the Shortcuts tab, and the Programs page) are
    // another view of the setting hotkeyOverlayEntries, a JSON object kept in a hidden text field: an action or a
    // program's .desktop file -> a title (shown with it), true (shown) or null (hidden); a missing one is shown or
    // not as niri's list says (`isDefault`). The setting is read and written like any other, so the niri import,
    // "Restore Defaults" and Apply keep working.
    struct OverlayRow
    {
        QString id;
        bool isDefault = false;
        QCheckBox *show = nullptr;
    };

    QJsonObject overlayEntries() const
    {
        const QJsonDocument doc = QJsonDocument::fromJson(m_overlayEntries->toPlainText().toUtf8());
        return doc.isObject() ? doc.object() : QJsonObject();
    }

    void refreshOverlay()
    {
        if (m_overlaySync) {
            return;
        }
        m_overlaySync = true;
        const QJsonObject entries = overlayEntries();
        for (const OverlayRow &row : std::as_const(m_overlayRows)) {
            const QJsonValue value = entries.value(row.id);
            const bool shown = value.isUndefined() ? row.isDefault : value.isBool() ? value.toBool() : !value.isNull();
            row.show->setChecked(shown);
        }
        m_overlaySync = false;
    }

    void overlayRowChanged(int index)
    {
        if (m_overlaySync) {
            return;
        }
        const OverlayRow &row = m_overlayRows.at(index);
        QJsonObject entries = overlayEntries();
        const QJsonValue old = entries.value(row.id);
        if (!row.show->isChecked()) {
            // hidden; a title stays in the setting only while the row is shown
            if (row.isDefault || !old.isUndefined()) {
                entries.insert(row.id, QJsonValue::Null);
            }
        } else if (!old.isString()) {
            // shown: niri's list shows it by itself, anything else needs an entry; a title already there is kept
            if (row.isDefault) {
                entries.remove(row.id);
            } else {
                entries.insert(row.id, true);
            }
        }
        m_overlaySync = true;
        m_overlayEntries->setPlainText(entries.isEmpty() ? QString() : QString::fromUtf8(QJsonDocument(entries).toJson(QJsonDocument::Compact)));
        m_overlaySync = false;
    }

    void addOverlayRow(const QString &id, bool isDefault, QCheckBox *show)
    {
        const int index = m_overlayRows.size();
        m_overlayRows.append({id, isDefault, show});
        connect(show, &QCheckBox::toggled, this, [this, index] { overlayRowChanged(index); });
    }

    // programs that have a shortcut in System Settings (kglobalshortcutsrc: a group per .desktop file with "_launch")
    void addProgramsPage(QWidget *form)
    {
        auto *groups = form->findChild<QListWidget *>(QStringLiteral("list_shortcutGroups"));
        auto *stack = form->findChild<QStackedWidget *>(QStringLiteral("stack_shortcuts"));
        if (!groups || !stack) {
            return;
        }
        struct Program
        {
            QString id, name, key;
        };
        QList<Program> programs;
        QDBusInterface accel(QStringLiteral("org.kde.kglobalaccel"), QStringLiteral("/kglobalaccel"), QStringLiteral("org.kde.KGlobalAccel"));
        const QDBusReply<QList<QDBusObjectPath>> paths = accel.call(QStringLiteral("allComponents"));
        for (const QDBusObjectPath &path : paths.value()) {
            QDBusInterface component(QStringLiteral("org.kde.kglobalaccel"), path.path(), QStringLiteral("org.kde.kglobalaccel.Component"));
            const QString id = component.property("uniqueName").toString();
            if (!id.endsWith(QLatin1String(".desktop")) || id == QLatin1String("kiri-mode.desktop")) {
                continue;
            }
            const auto keys = KGlobalAccel::self()->globalShortcut(id, QStringLiteral("_launch"));
            if (keys.isEmpty() || keys.first().isEmpty()) {
                continue;
            }
            const QString name = component.property("friendlyName").toString();
            programs.append({id, name.isEmpty() ? id : name, keys.first().toString(QKeySequence::PortableText)});
        }
        std::sort(programs.begin(), programs.end(), [](const Program &a, const Program &b) { return a.name.localeAwareCompare(b.name) < 0; });
        if (programs.isEmpty()) {
            return;
        }

        auto *page = new QWidget;
        auto *outer = new QVBoxLayout(page);
        outer->setContentsMargins(0, 0, 0, 0);
        auto *note = new QLabel(tr("Programs with a shortcut in System Settings. The hotkey overlay lists the ones with a Meta key as \"Spawn <name>\"; tick or untick one to change that."));
        note->setWordWrap(true);
        outer->addWidget(note);
        auto *grid = new QGridLayout;
        grid->setVerticalSpacing(2);
        grid->addWidget(new QLabel(tr("Program")), 0, 0);
        grid->addWidget(new QLabel(tr("Shortcut")), 0, 1);
        auto *header = new QLabel(tr("Overlay"));
        header->setToolTip(tr("Show in the hotkey overlay (Meta+Shift+/)"));
        grid->addWidget(header, 0, 2, Qt::AlignHCenter);
        int row = 1;
        for (const Program &program : std::as_const(programs)) {
            grid->addWidget(new QLabel(program.name), row, 0);
            auto *key = new QLabel(QKeySequence(program.key, QKeySequence::PortableText).toString(QKeySequence::NativeText));
            key->setEnabled(false);
            grid->addWidget(key, row, 1);
            auto *show = new QCheckBox;
            show->setToolTip(tr("Show in the hotkey overlay (Meta+Shift+/)"));
            grid->addWidget(show, row, 2, Qt::AlignHCenter);
            addOverlayRow(program.id, program.key.contains(QLatin1String("Meta")), show);
            ++row;
        }
        grid->setColumnStretch(3, 1);
        outer->addLayout(grid);
        outer->addStretch();
        auto *scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setWidget(page);
        groups->addItem(tr("Programs"));
        stack->addWidget(scroll);
    }

    void addOverlayControls(QWidget *form)
    {
        m_overlayEntries = form->findChild<QPlainTextEdit *>(QStringLiteral("kcfg_hotkeyOverlayEntries"));
        if (!m_overlayEntries) {
            return;
        }
        const auto boxes = form->findChildren<QCheckBox *>(QRegularExpression(QStringLiteral("^overlayShow_")));
        for (QCheckBox *show : boxes) {
            addOverlayRow(show->objectName().mid(12).replace(QLatin1Char('_'), QLatin1Char('-')), show->property("overlayDefault").toBool(), show);
        }
        addProgramsPage(form);
        connect(m_overlayEntries, &QPlainTextEdit::textChanged, this, [this] { refreshOverlay(); });
        refreshOverlay();
        fitShortcutPages(form);
        // wide enough for every tab to show without the tab bar's scroll arrows
        if (auto *tabs = form->findChild<QTabWidget *>()) {
            form->setMinimumWidth(tabs->tabBar()->sizeHint().width() + 48);
        }
    }

    // the grids shrink to the page (long names and warnings wrap), so they never need a horizontal scroll bar
    void fitShortcutPages(QWidget *form)
    {
        const auto areas = form->findChildren<QScrollArea *>();
        for (QScrollArea *area : areas) {
            if (area->objectName().startsWith(QLatin1String("scroll_shortcuts_")) || area->parentWidget() == form->findChild<QStackedWidget *>(QStringLiteral("stack_shortcuts"))) {
                area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
            }
        }
    }

    // opened from the hotkey overlay: the Shortcuts tab, on the row of `action`, its key field focused
    void selectShortcut(const QString &action)
    {
        QString key = action;
        key.replace(QLatin1Char('-'), QLatin1Char('_'));
        auto *field = widget()->findChild<QWidget *>(QStringLiteral("kcfg_key1_") + key);
        auto *tabs = widget()->findChild<QTabWidget *>(QStringLiteral("tabContainer"));
        auto *groups = widget()->findChild<QListWidget *>(QStringLiteral("list_shortcutGroups"));
        auto *stack = widget()->findChild<QStackedWidget *>(QStringLiteral("stack_shortcuts"));
        if (!field || !tabs || !groups || !stack) {
            return;
        }
        if (auto *tab = widget()->findChild<QWidget *>(QStringLiteral("tab_Shortcuts"))) {
            tabs->setCurrentWidget(tab);
        }
        for (int i = 0; i < stack->count(); ++i) {
            if (stack->widget(i)->isAncestorOf(field)) {
                groups->setCurrentRow(i);
                if (auto *scroll = stack->widget(i)->findChild<QScrollArea *>()) {
                    scroll->ensureWidgetVisible(field);
                }
                break;
            }
        }
        field->setFocus(Qt::OtherFocusReason);
    }

    // "Import niri config..." under the paste box: converts a niri config.kdl with niri2kiri --json and puts the
    // result into the widgets (Apply or OK saves, like any other change)
    void addImportButton(QWidget *form)
    {
        QWidget *anchor = form->findChild<QWidget *>(QStringLiteral("kcfg_niriConfigEnabled"));
        auto *grid = anchor && anchor->parentWidget() ? qobject_cast<QFormLayout *>(anchor->parentWidget()->layout()) : nullptr;
        if (!grid) {
            return;
        }
        auto *button = new QPushButton(QIcon::fromTheme(QStringLiteral("document-import")), tr("Import niri config..."));
        button->setToolTip(tr("Convert a niri config.kdl into this dialog's settings, shortcuts and window rules, once. "
                              "Nothing is saved until you press Apply. Things Kiri has no use for are listed afterwards."));
        grid->addRow(button);
        connect(button, &QPushButton::clicked, this, [this, form] {
            importNiri(form);
        });
    }

    static QString findConverter()
    {
        for (const char *name : {"niri2kiri", "niri2kiri.py"}) {
            const QString found = QStandardPaths::findExecutable(QString::fromLatin1(name));
            if (!found.isEmpty()) {
                return found;
            }
        }
        const QStringList dirs{QDir::homePath() + QStringLiteral("/.local/bin"), QDir::homePath() + QStringLiteral("/bin"), QStringLiteral("/usr/local/bin"), QStringLiteral("/usr/bin")};
        for (const QString &dir : dirs) {
            for (const char *name : {"niri2kiri", "niri2kiri.py"}) {
                const QFileInfo info(dir + QLatin1Char('/') + QLatin1String(name));
                if (info.isExecutable()) {
                    return info.filePath();
                }
            }
        }
        return {};
    }

    void importNiri(QWidget *form)
    {
        QWidget *box = form->window();
        const QString tool = findConverter();
        if (tool.isEmpty()) {
            QMessageBox::warning(box, tr("Import niri config"),
                                 tr("The converter niri2kiri was not found. It is installed by Kiri's install.sh (as ~/.local/bin/niri2kiri); "
                                    "run ./install.sh again from the release, or copy tools/niri2kiri.py to ~/.local/bin/niri2kiri."));
            return;
        }
        auto *paste = form->findChild<QPlainTextEdit *>(QStringLiteral("kcfg_niriConfig"));
        QString file;
        QTemporaryFile temp;
        if (paste && !paste->toPlainText().trimmed().isEmpty()
            && QMessageBox::question(box, tr("Import niri config"), tr("Import the config pasted in the box below (Yes), or choose a file (No)?")) == QMessageBox::Yes) {
            if (!temp.open()) {
                return;
            }
            temp.write(paste->toPlainText().toUtf8());
            temp.flush();
            file = temp.fileName();
        } else {
            const QString start = QDir::homePath() + QStringLiteral("/.config/niri/config.kdl");
            file = QFileDialog::getOpenFileName(box, tr("Choose a niri config"), QFileInfo::exists(start) ? start : QDir::homePath() + QStringLiteral("/.config/niri"),
                                                tr("niri config (*.kdl);;All files (*)"));
            if (file.isEmpty()) {
                return;
            }
        }
        QProcess proc;
        proc.start(tool, {QStringLiteral("--json"), file});
        if (!proc.waitForFinished(30000) || proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
            QMessageBox::warning(box, tr("Import niri config"), tr("niri2kiri failed:\n%1").arg(QString::fromUtf8(proc.readAllStandardError()).left(1500)));
            return;
        }
        QJsonParseError err;
        const QJsonObject json = QJsonDocument::fromJson(proc.readAllStandardOutput(), &err).object();
        if (!json.contains(QStringLiteral("settings"))) {
            QMessageBox::warning(box, tr("Import niri config"), tr("niri2kiri printed something unexpected (%1).").arg(err.errorString()));
            return;
        }

        QHash<QString, QWidget *> byKey;
        for (auto it = m_settings.constBegin(); it != m_settings.constEnd(); ++it) {
            byKey.insert(it.key()->objectName().mid(5), const_cast<QWidget *>(it.key()));
        }
        int changed = 0, same = 0, keys = 0;
        QStringList noWidget;
        auto put = [&](const QString &key, const QJsonValue &value, bool isKey) {
            QWidget *w = byKey.value(key);
            if (!w) {
                noWidget << key;
                return;
            }
            const Setting &s = m_settings[w];
            const QByteArray prop = s.prop.name;
            const QVariant old = w->property(prop.constData());
            QVariant now;
            if (old.metaType().id() == QMetaType::QKeySequence) {
                now = QVariant::fromValue(QKeySequence(value.toString(), QKeySequence::PortableText));
            } else if (auto *combo = qobject_cast<QComboBox *>(w)) {
                int index = combo->findData(value.toVariant());
                if (index < 0) {
                    index = combo->findText(value.toVariant().toString(), Qt::MatchFixedString);
                }
                if (index < 0) {
                    noWidget << key;
                    return;
                }
                now = index;
            } else if (qobject_cast<QRadioButton *>(w)) {
                if (!value.toBool()) {
                    return; // radio buttons are switched on, never off: the group does the rest
                }
                now = true;
            } else if (value.isBool()) {
                now = value.toBool();
            } else if (value.isDouble()) {
                now = old.metaType().id() == QMetaType::Double ? QVariant(value.toDouble()) : QVariant(int(std::lround(value.toDouble())));
            } else {
                now = value.toVariant().toString();
            }
            if (sameValue(old, now) || (old.metaType().id() == QMetaType::QKeySequence && old.value<QKeySequence>() == now.value<QKeySequence>())) {
                ++same;
            } else {
                w->setProperty(prop.constData(), now);
                ++changed;
            }
            keys += isKey;
        };
        const QJsonObject settings = json[QStringLiteral("settings")].toObject();
        for (auto it = settings.constBegin(); it != settings.constEnd(); ++it) {
            put(it.key(), it.value(), false);
        }
        const QJsonObject keyFields = json[QStringLiteral("keyFields")].toObject();
        for (auto it = keyFields.constBegin(); it != keyFields.constEnd(); ++it) {
            put(it.key(), it.value(), true);
        }
        // the converted values are real settings now: stop the in-memory overlay from applying the text again
        if (auto *enabled = form->findChild<QCheckBox *>(QStringLiteral("kcfg_niriConfigEnabled"))) {
            enabled->setChecked(false);
        }
        refreshAll();
        setNeedsSave(true);

        int spawns = 0;
        QStringList skipped;
        for (const QJsonValue &v : json[QStringLiteral("skipped")].toArray()) {
            const QString line = v.toString();
            if (line.contains(QLatin1String("starts a program"))) {
                ++spawns;
            } else {
                skipped << line;
            }
        }
        QString text = tr("Filled in %1 settings and %2 shortcut keys in this dialog (%3 of them already had that value). Press Apply to save them.")
                           .arg(changed + same - keys).arg(keys).arg(same);
        if (spawns) {
            text += tr("\n\n%1 binds that start programs were not imported. To turn them into Plasma shortcuts, run: niri2kiri --apply <your config.kdl>").arg(spawns);
        }
        text += tr("\n\nSkipped: %1 things Kiri has no use for (details below).").arg(skipped.size() + noWidget.size());
        text += tr("\n\n\"Use this niri config\" was switched off, so the pasted text no longer overrides your settings.");
        QMessageBox done(QMessageBox::Information, tr("Import niri config"), text, QMessageBox::Ok, box);
        QStringList detail = skipped;
        for (const QString &k : std::as_const(noWidget)) {
            detail << tr("%1: no setting on this page").arg(k);
        }
        done.setDetailedText(detail.join(QLatin1Char('\n')));
        done.exec();
    }

    // Shortcuts tab: an empty field shows the key System Settings has for that action (grey), and a key that another
    // action also uses gets a warning at the end of the row. Nothing is written to kwinrc or to other components.
    struct KeyRow
    {
        QString action; // the config name's tail ("focus_left")
        QWidget *field[2] = {nullptr, nullptr};
        QLabel *warning = nullptr;
        QStringList active; // keys now active in System Settings, one per field
    };

    // the keys kglobalacceld has for Kiri's actions, from kglobalshortcutsrc: "keys,default keys,friendly name"
    QHash<QString, QStringList> activeKeys() const
    {
        QHash<QString, QStringList> result;
        KSharedConfig::Ptr rc = KSharedConfig::openConfig(QStringLiteral("kglobalshortcutsrc"), KConfig::SimpleConfig);
        rc->reparseConfiguration();
        const KConfigGroup group = rc->group(QStringLiteral("kiri"));
        const auto names = group.keyList();
        for (const QString &name : names) {
            const QStringList parts = group.readEntry(name, QStringList());
            if (!parts.isEmpty()) {
                const QString keys = parts.first();
                result.insert(QString(name).replace(QLatin1Char('-'), QLatin1Char('_')),
                              keys == QLatin1String("none") ? QStringList() : keys.split(QLatin1Char('\t'), Qt::SkipEmptyParts));
            }
        }
        return result;
    }

    // KWin's own actions that Kiri copies its keys to (Plasma mode); they are not clashes
    static bool isTwin(const KGlobalShortcutInfo &info)
    {
        static const QSet<QString> twins{QStringLiteral("Window Move Center"), QStringLiteral("Window Close"), QStringLiteral("Window Fullscreen"),
                                         QStringLiteral("Window Maximize"), QStringLiteral("Switch to Next Desktop"),
                                         QStringLiteral("Switch to Previous Desktop"), QStringLiteral("Overview")};
        return info.componentUniqueName() == QLatin1String("kwin")
            && (twins.contains(info.uniqueName()) || info.uniqueName().startsWith(QLatin1String("Switch to Desktop ")));
    }

    void addShortcutHints(QWidget *form)
    {
        QHash<QString, KeyRow> rows;
        const auto fields = form->findChildren<QWidget *>();
        for (QWidget *w : fields) {
            const QString name = w->objectName();
            if (!w->inherits("KKeySequenceWidget") || (!name.startsWith(QLatin1String("kcfg_key1_")) && !name.startsWith(QLatin1String("kcfg_key2_")))) {
                continue;
            }
            const int slot = name.at(8).digitValue() - 1;
            KeyRow &row = rows[name.mid(10)];
            row.action = name.mid(10);
            row.field[slot] = w;
        }
        for (KeyRow &row : rows) {
            if (!row.field[0] || !row.field[1]) {
                continue;
            }
            auto *grid = qobject_cast<QGridLayout *>(layoutOf(row.field[0]->parentWidget()->layout(), row.field[0]));
            if (!grid) {
                continue;
            }
            int r, c, rs, cs;
            grid->getItemPosition(grid->indexOf(row.field[0]), &r, &c, &rs, &cs);
            row.warning = new QLabel;
            QPalette pal = row.warning->palette();
            pal.setColor(QPalette::WindowText, QColor(0xc0, 0x6a, 0x00));
            row.warning->setPalette(pal);
            row.warning->setFont(QFontDatabase::systemFont(QFontDatabase::SmallestReadableFont));
            row.warning->setWordWrap(true);
            row.warning->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            row.warning->setVisible(false);
            // a small line under the name, so the grid needs no column for it
            if (QLayoutItem *item = grid->itemAtPosition(r, 0); item && item->widget()) {
                QWidget *name = item->widget();
                grid->removeWidget(name);
                auto *cell = new QWidget;
                auto *box = new QVBoxLayout(cell);
                box->setContentsMargins(0, 0, 0, 0);
                box->setSpacing(0);
                box->addWidget(name);
                box->addWidget(row.warning);
                grid->addWidget(cell, r, 0);
            }
            m_keyRows.append(row);
        }
        for (int i = 0; i < m_keyRows.size(); ++i) {
            for (QWidget *w : m_keyRows[i].field) {
                connect(w, SIGNAL(keySequenceChanged(QKeySequence)), this, SLOT(keyChanged()));
            }
        }
        refreshKeyHints();
    }

    void refreshKeyHints()
    {
        const auto active = activeKeys();
        for (int i = 0; i < m_keyRows.size(); ++i) {
            m_keyRows[i].active = active.value(m_keyRows[i].action);
            refreshKeyRow(i);
        }
    }

    // text of the button inside the key widget; empty fields show the active key in grey
    static void showHint(QWidget *w, const QString &key)
    {
        auto *button = w->findChild<QPushButton *>();
        if (!button) {
            return;
        }
        QPalette pal = w->palette();
        if (w->property("keySequence").value<QKeySequence>().isEmpty() && !key.isEmpty()) {
            button->setText(key);
            w->setToolTip(QObject::tr("The key System Settings has for this action"));
            pal.setColor(QPalette::ButtonText, pal.color(QPalette::Disabled, QPalette::ButtonText));
        }
        button->setPalette(pal);
    }

    void refreshKeyRow(int i)
    {
        KeyRow &row = m_keyRows[i];
        QStringList shown;
        for (int slot = 0; slot < 2; ++slot) {
            const QKeySequence own = row.field[slot]->property("keySequence").value<QKeySequence>();
            const QString key = own.isEmpty() ? row.active.value(slot) : own.toString(QKeySequence::PortableText);
            // the button repaints its text after the change signal, so set ours afterwards
            QTimer::singleShot(0, row.field[slot], [w = row.field[slot], k = row.active.value(slot)] {
                showHint(w, k);
            });
            if (!key.isEmpty()) {
                shown << key;
            }
        }
        QStringList warnings;
        const QString kiriComponent = QStringLiteral("kiri");
        for (const QString &key : std::as_const(shown)) {
            const auto infos = KGlobalAccel::globalShortcutsByKey(QKeySequence::fromString(key, QKeySequence::PortableText));
            QStringList others;
            for (const KGlobalShortcutInfo &info : infos) {
                const bool same = info.componentUniqueName() == kiriComponent && info.uniqueName().replace(QLatin1Char('-'), QLatin1Char('_')) == row.action;
                if (!same && !isTwin(info)) {
                    others << info.friendlyName();
                }
            }
            others.removeDuplicates();
            if (!others.isEmpty()) {
                warnings << tr("%1 is also %2").arg(key, others.join(QLatin1String(", ")));
            }
        }
        row.warning->setText(warnings.join(QLatin1String("; ")));
        row.warning->setVisible(!warnings.isEmpty());
        row.warning->setToolTip(warnings.isEmpty() ? QString() : tr("Both actions use this key; only one of them gets it. Change one of them in System Settings > Shortcuts."));
    }

    void addResetButtons(QWidget *form)
    {
        auto *tabs = form->findChild<QTabWidget *>();
        if (!tabs) {
            return;
        }
        m_pageUnits.resize(tabs->count());
        m_pageButtons.resize(tabs->count());

        QHash<QWidget *, int> radioUnits; // radio buttons of one group box are one setting
        const auto widgets = form->findChildren<QWidget *>();
        for (QWidget *w : widgets) {
            if (!w->objectName().startsWith(QLatin1String("kcfg_"))) {
                continue;
            }
            KConfigSkeletonItem *item = m_loader->findItemByName(w->objectName().mid(5));
            if (!item) {
                continue;
            }
            Setting s{propertyOf(w), item};
            if (s.prop.name.isEmpty()) {
                continue;
            }
            m_settings.insert(w, s);

            int page = -1;
            for (int i = 0; i < tabs->count() && page < 0; ++i) {
                if (tabs->widget(i)->isAncestorOf(w)) {
                    page = i;
                }
            }
            if (page < 0) {
                continue;
            }
            // shortcut fields sit two to a row of a grid, one button serves both
            QLayout *where = layoutOf(w->parentWidget()->layout(), w);
            auto *grid = qobject_cast<QGridLayout *>(where);
            auto *form = qobject_cast<QFormLayout *>(where);
            const bool radio = qobject_cast<QRadioButton *>(w);
            int unit = -1;
            if (grid) {
                int row, col, rs, cs;
                grid->getItemPosition(grid->indexOf(w), &row, &col, &rs, &cs);
                const QPair<QLayout *, int> key(grid, row);
                if (!m_rowUnits.contains(key)) {
                    m_rowUnits[key] = newUnit(page);
                    QToolButton *button = m_units[m_rowUnits[key]].button;
                    QSizePolicy policy = button->sizePolicy();
                    policy.setRetainSizeWhenHidden(true); // the column keeps its width
                    button->setSizePolicy(policy);
                    grid->addWidget(button, row, 3);
                }
                unit = m_rowUnits[key];
            } else if (form) {
                QWidget *group = w->parentWidget();
                if (radio && radioUnits.contains(group)) {
                    unit = radioUnits[group];
                } else {
                    unit = newUnit(page);
                    if (radio) {
                        radioUnits[group] = unit;
                    }
                    placeBeside(form, w, m_units[unit].button);
                }
            }
            if (unit < 0) {
                continue;
            }
            m_units[unit].widgets << w;
            m_unitOf.insert(w, unit);
            if (s.prop.notify.isValid()) {
                const QMetaMethod slot = metaObject()->method(metaObject()->indexOfSlot("refresh()"));
                connect(w, s.prop.notify, this, slot);
            }
        }
        for (int u = 0; u < m_units.size(); ++u) {
            connect(m_units[u].button, &QToolButton::clicked, this, [this, u] {
                resetUnit(u);
            });
        }

        // "Reset page" at the bottom right of every tab
        for (int i = 0; i < tabs->count(); ++i) {
            auto *button = new QPushButton(QIcon::fromTheme(QStringLiteral("edit-undo")), tr("Reset page"));
            button->setToolTip(tr("Reset every setting on this page to its default"));
            auto *row = new QHBoxLayout;
            row->setContentsMargins(6, 0, 6, 6);
            row->addStretch();
            row->addWidget(button);
            static_cast<QBoxLayout *>(tabs->widget(i)->layout())->addLayout(row);
            m_pageButtons[i] = button;
            connect(button, &QPushButton::clicked, this, [this, i] {
                for (int u : std::as_const(m_pageUnits[i])) {
                    resetUnit(u);
                }
            });
        }
        refreshAll();
    }

    int newUnit(int page)
    {
        Unit unit;
        unit.page = page;
        unit.button = new QToolButton;
        unit.button->setIcon(QIcon::fromTheme(QStringLiteral("edit-undo")));
        unit.button->setToolTip(tr("Reset to default"));
        unit.button->setAutoRaise(true);
        unit.button->setFocusPolicy(Qt::TabFocus);
        unit.button->setFixedSize(unit.button->sizeHint());
        // hidden while the value is the default
        unit.button->hide();
        m_units << unit;
        m_pageUnits[page] << m_units.size() - 1;
        return m_units.size() - 1;
    }

    // The button floats just right of the widget (it is not part of the layout, so the widget keeps the size it
    // has without it). The form keeps a strip free at its right edge for the button.
    void placeBeside(QFormLayout *form, QWidget *w, QToolButton *button)
    {
        if (!m_stripped.contains(form)) {
            m_stripped.insert(form);
            QMargins m = form->contentsMargins();
            form->setContentsMargins(m.left(), m.top(), m.right() + ButtonStrip, m.bottom());
        }
        button->setParent(w->parentWidget());
        m_anchors.insert(w, button);
        w->installEventFilter(this);
        place(w, button);
    }

    static void place(QWidget *w, QToolButton *button)
    {
        button->move(w->geometry().right() + 4, w->geometry().top() + (w->height() - button->sizeHint().height()) / 2);
        button->raise();
        button->setVisible(button->property("wanted").toBool() && w->isVisible());
    }

public:
    bool eventFilter(QObject *o, QEvent *e) override
    {
        switch (e->type()) {
        case QEvent::Move:
        case QEvent::Resize:
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::ParentChange: {
            const auto it = m_anchors.constFind(o);
            if (it != m_anchors.constEnd()) {
                place(static_cast<QWidget *>(o), *it);
            }
            break;
        }
        default:
            break;
        }
        return KCModule::eventFilter(o, e);
    }

private:
    bool isDefault(const QWidget *w) const
    {
        const Setting &s = m_settings[w];
        return sameValue(w->property(s.prop.name.constData()), s.item->getDefault());
    }

    bool unitIsDefault(int u) const
    {
        const auto &widgets = m_units[u].widgets;
        return std::all_of(widgets.begin(), widgets.end(), [this](QWidget *w) { return isDefault(w); });
    }

    void refreshUnit(int u)
    {
        QToolButton *button = m_units[u].button;
        button->setProperty("wanted", !unitIsDefault(u));
        if (QWidget *anchor = m_units[u].widgets.value(0); anchor && m_anchors.contains(anchor)) {
            place(anchor, button);
        } else {
            button->setVisible(button->property("wanted").toBool());
        }
    }

    void refreshPage(int page)
    {
        const auto &units = m_pageUnits[page];
        m_pageButtons[page]->setEnabled(!std::all_of(units.begin(), units.end(), [this](int u) { return unitIsDefault(u); }));
    }

    void refreshAll()
    {
        for (int u = 0; u < m_units.size(); ++u) {
            refreshUnit(u);
        }
        for (int i = 0; i < m_pageButtons.size(); ++i) {
            refreshPage(i);
        }
    }

    void resetUnit(int u)
    {
        // the radio button that is on by default goes first, the others follow its group
        auto widgets = m_units[u].widgets;
        std::stable_sort(widgets.begin(), widgets.end(), [this](QWidget *a, QWidget *b) {
            return m_settings[a].item->getDefault().toBool() > m_settings[b].item->getDefault().toBool();
        });
        for (QWidget *w : std::as_const(widgets)) {
            if (isDefault(w)) {
                continue;
            }
            const Setting &s = m_settings[w];
            QVariant def = s.item->getDefault();
            if (s.prop.name == "color") {
                def = QColor(def.toString());
            }
            w->setProperty(s.prop.name.constData(), def);
        }
        refreshUnit(u);
        refreshPage(m_units[u].page);
    }

    static constexpr int ButtonStrip = 28; // px kept free at the right of a form for the reset buttons
    QString m_id;
    // this page holds org.kde.kiri.Settings (another one open at the same time may not)
    bool m_ownsService = false;
    QList<KeyRow> m_keyRows;
    QList<OverlayRow> m_overlayRows;
    QPlainTextEdit *m_overlayEntries = nullptr;
    bool m_overlaySync = false;
    QSet<QFormLayout *> m_stripped;
    QHash<const QObject *, QToolButton *> m_anchors;
    KConfigLoader *m_loader = nullptr;
    QHash<const QWidget *, Setting> m_settings;
    QHash<const QObject *, int> m_unitOf;
    QHash<QPair<QLayout *, int>, int> m_rowUnits;
    QList<Unit> m_units;
    QList<QList<int>> m_pageUnits;
    QList<QPushButton *> m_pageButtons;
};

class KiriConfigFactory : public KPluginFactory
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.kde.KPluginFactory" FILE "kiri_config.json")
    Q_INTERFACES(KPluginFactory)

protected:
    QObject *create(const char *iface, QWidget *parentWidget, QObject *, const QVariantList &args) override
    {
        if (qstrcmp(iface, "KCModule") != 0 || args.isEmpty()) {
            return nullptr;
        }
        // "kiri <action>": the second word is a shortcut to show (from the hotkey overlay)
        return new KiriConfig(args.at(0).toString(), args.size() > 1 ? args.at(1).toString() : QString(), parentWidget);
    }
};

#include "KiriConfig.moc"
