#include "settingsmodel.h"
#include "gamepadmanager.h"

#include <QDebug>
#include <QFile>
#include <QSaveFile>
#include <QTextStream>
#include <QRegularExpression>

namespace {

// 界面上的 18 个动作（顺序就是显示顺序）
const QStringList &actionList()
{
    static const QStringList list = {
        "DPad U", "DPad D", "DPad L", "DPad R",
        "A Button", "B Button", "Start", "Z Trig",
        "C Button U", "C Button D", "C Button L", "C Button R",
        "L Trig", "R Trig",
        "Stick U", "Stick D", "Stick L", "Stick R"
    };
    return list;
}

QString keyName(int qtKey)
{
    if (qtKey <= 0) return QStringLiteral("None");
    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) return QString(QChar(qtKey));
    if (qtKey >= Qt::Key_0 && qtKey <= Qt::Key_9) return QString(QChar(qtKey));
    switch (qtKey) {
    case Qt::Key_Up: return "Up";
    case Qt::Key_Down: return "Down";
    case Qt::Key_Left: return "Left";
    case Qt::Key_Right: return "Right";
    case Qt::Key_Space: return "Space";
    case Qt::Key_Return: case Qt::Key_Enter: return "Enter";
    case Qt::Key_Tab: return "Tab";
    case Qt::Key_Shift: return "Shift";
    case Qt::Key_Control: return "Ctrl";
    case Qt::Key_Alt: return "Alt";
    case Qt::Key_Escape: return "Esc";
    case Qt::Key_Backspace: return "Backspace";
    default: break;
    }
    for (int i = 1; i <= 12; ++i)
        if (qtKey == Qt::Key_F1 + i - 1) return QStringLiteral("F%1").arg(i);
    return QStringLiteral("Key %1").arg(qtKey);
}

QString gamepadLabel(const QString &value)
{
    static const QRegularExpression btn(QStringLiteral(R"(^button\((\d+)\)$)"));
    static const QRegularExpression axis(QStringLiteral(R"(^axis\((\d+)([+-])\)$)"));
    auto m = btn.match(value);
    if (m.hasMatch()) return QStringLiteral("Btn %1").arg(m.captured(1));
    m = axis.match(value);
    if (m.hasMatch()) return QStringLiteral("Axis %1%2").arg(m.captured(1), m.captured(2));
    return value;
}

} // namespace

SettingsModel::SettingsModel(QObject *parent)
    : QObject(parent), m_settings("duleell", "Mupen64PlusQtQML")
{
    m_romDirectory = m_settings.value("romDirectory", "").toString();
    m_videoPlugin = m_settings.value("videoPlugin", "").toString();
    m_autoScanOnStartup = m_settings.value("autoScanOnStartup", true).toBool();
    m_theme = m_settings.value("theme", "Dark").toString();

    // 旧版本写死的是 Xbox 风格默认值（button(0)/button(11)…），对手柄并不通用。
    // 升到 2 之后，手柄玩家的绑定改为按这支手柄的真实 SDL 映射现算。
    if (m_settings.value("Input/BindVersion", 1).toInt() < 2) {
        for (int p = 0; p < PlayerCount; ++p)
            for (const QString &a : actionList())
                m_settings.remove(QStringLiteral("Input/P%1/%2").arg(p + 1).arg(a));
        m_settings.setValue("Input/BindVersion", 2);
    }
}

void SettingsModel::setRomDirectory(const QString &path)
{
    if (m_romDirectory == path) return;
    m_romDirectory = path;
    m_settings.setValue("romDirectory", path);
    emit romDirectoryChanged();
}

void SettingsModel::setVideoPlugin(const QString &plugin)
{
    if (m_videoPlugin == plugin) return;
    m_videoPlugin = plugin;
    m_settings.setValue("videoPlugin", plugin);
    emit videoPluginChanged();
}

void SettingsModel::setAutoScanOnStartup(bool autoScan)
{
    if (m_autoScanOnStartup == autoScan) return;
    m_autoScanOnStartup = autoScan;
    m_settings.setValue("autoScanOnStartup", autoScan);
    emit autoScanOnStartupChanged();
}

void SettingsModel::setTheme(const QString &theme)
{
    if (m_theme == theme) return;
    m_theme = theme;
    m_settings.setValue("theme", theme);
    emit themeChanged();
}

QStringList SettingsModel::actions() const
{
    return actionList();
}

QString SettingsModel::playerDevice(int player) const
{
    return m_settings.value(QStringLiteral("Input/P%1/device").arg(player + 1),
                            player == 0 ? "keyboard" : "keyboard").toString();
}

void SettingsModel::setPlayerDevice(int player, const QString &device)
{
    m_settings.setValue(QStringLiteral("Input/P%1/device").arg(player + 1), device);
    emit playerChanged(player);
}

int SettingsModel::playerPad(int player) const
{
    return m_settings.value(QStringLiteral("Input/P%1/pad").arg(player + 1), 0).toInt();
}

void SettingsModel::setPlayerPad(int player, int padIndex)
{
    m_settings.setValue(QStringLiteral("Input/P%1/pad").arg(player + 1), padIndex);
    emit playerChanged(player);
}

int SettingsModel::playerPak(int player) const
{
    // 默认 Rumble Pak（5）：N64 单口只能插一个扩展包，第一方大作基本都是卡带存档 + 震动
    return m_settings.value(QStringLiteral("Input/P%1/pak").arg(player + 1), 5).toInt();
}

void SettingsModel::setPlayerPak(int player, int pak)
{
    m_settings.setValue(QStringLiteral("Input/P%1/pak").arg(player + 1), pak);
    emit playerChanged(player);
}

int SettingsModel::gamePak(const QString &gameId) const
{
    if (gameId.isEmpty()) return -1;
    return m_settings.value(QStringLiteral("Games/%1/pak").arg(gameId), -1).toInt();
}

void SettingsModel::setGamePak(const QString &gameId, int pak)
{
    if (gameId.isEmpty()) return;
    if (pak < 0)
        m_settings.remove(QStringLiteral("Games/%1/pak").arg(gameId));
    else
        m_settings.setValue(QStringLiteral("Games/%1/pak").arg(gameId), pak);
    emit playerChanged(0);
}

QString SettingsModel::defaultBinding(int player, const QString &action) const
{
    Q_UNUSED(player)
    const bool pad = false;   // 默认是键盘；切到手柄时由 UI 调 resetPlayer() 填手柄默认值
    Q_UNUSED(pad)

    static const QHash<QString, int> keyboardDefaults = {
        {"DPad U", Qt::Key_Up},   {"DPad D", Qt::Key_Down},
        {"DPad L", Qt::Key_Left}, {"DPad R", Qt::Key_Right},
        {"A Button", Qt::Key_X},  {"B Button", Qt::Key_C},
        {"Start", Qt::Key_Return},{"Z Trig", Qt::Key_Z},
        {"C Button U", Qt::Key_I}, {"C Button D", Qt::Key_K},
        {"C Button L", Qt::Key_J}, {"C Button R", Qt::Key_L},
        {"L Trig", Qt::Key_A},    {"R Trig", Qt::Key_S},
        {"Stick U", Qt::Key_I},   {"Stick D", Qt::Key_K},
        {"Stick L", Qt::Key_J},   {"Stick R", Qt::Key_L},
    };
    return QStringLiteral("k:%1").arg(keyboardDefaults.value(action, 0));
}

QString SettingsModel::binding(int player, const QString &action) const
{
    const QString key = QStringLiteral("Input/P%1/%2").arg(player + 1).arg(action);
    if (m_settings.contains(key))
        return m_settings.value(key).toString();

    // 手柄玩家：没有自定义过就按这支手柄真实的 SDL 映射来（A/B 位置、DPad 是 hat 还是按钮都跟着变）
    if (playerDevice(player) != "keyboard") {
        const QString real = GamepadManager::instance()
                ->defaultsForPad(playerPad(player)).value(action).toString();
        if (!real.isEmpty()) return real;
    }
    return defaultBinding(player, action);
}

void SettingsModel::setBinding(int player, const QString &action, const QString &value)
{
    m_settings.setValue(QStringLiteral("Input/P%1/%2").arg(player + 1).arg(action), value);
    emit playerChanged(player);
}

QString SettingsModel::bindingLabel(int player, const QString &action) const
{
    const QString v = binding(player, action);
    if (v.startsWith("k:")) return keyName(v.mid(2).toInt());
    if (v.isEmpty()) return QStringLiteral("None");
    return gamepadLabel(v);
}

void SettingsModel::resetPlayer(int player)
{
    const bool pad = playerDevice(player) != "keyboard";

    static const QHash<QString, QString> padDefaults = {
        {"DPad U", "button(11)"}, {"DPad D", "button(12)"},
        {"DPad L", "button(13)"}, {"DPad R", "button(14)"},
        {"A Button", "button(0)"}, {"B Button", "button(1)"},
        {"Start", "button(7)"},    {"Z Trig", "button(2)"},
        {"C Button U", "axis(3-)"}, {"C Button D", "axis(3+)"},
        {"C Button L", "axis(2-)"}, {"C Button R", "axis(2+)"},
        {"L Trig", "button(4)"},    {"R Trig", "button(5)"},
        {"Stick U", "axis(1-)"},    {"Stick D", "axis(1+)"},
        {"Stick L", "axis(0-)"},    {"Stick R", "axis(0+)"},
    };

    QVariantMap realPad;
    if (pad)
        realPad = GamepadManager::instance()->defaultsForPad(playerPad(player));

    for (const QString &a : actionList()) {
        QString v;
        if (pad) {
            v = realPad.value(a).toString();
            if (v.isEmpty())
                v = padDefaults.value(a, QStringLiteral("button(0)"));
        } else {
            v = defaultBinding(player, a);
        }
        m_settings.setValue(QStringLiteral("Input/P%1/%2").arg(player + 1).arg(a), v);
    }
    emit playerChanged(player);
}

int SettingsModel::qtKeyToScancode(int qtKey)
{
    // SDL2 scancode（USB HID usage）
    if (qtKey >= Qt::Key_A && qtKey <= Qt::Key_Z) return 4 + (qtKey - Qt::Key_A);
    if (qtKey >= Qt::Key_1 && qtKey <= Qt::Key_9) return 30 + (qtKey - Qt::Key_1);
    if (qtKey == Qt::Key_0) return 39;
    if (qtKey >= Qt::Key_F1 && qtKey <= Qt::Key_F12) return 58 + (qtKey - Qt::Key_F1);
    switch (qtKey) {
    case Qt::Key_Return: case Qt::Key_Enter: return 40;
    case Qt::Key_Escape: return 41;
    case Qt::Key_Backspace: return 42;
    case Qt::Key_Tab: return 43;
    case Qt::Key_Space: return 44;
    case Qt::Key_Minus: return 45;
    case Qt::Key_Equal: return 46;
    case Qt::Key_BracketLeft: return 47;
    case Qt::Key_BracketRight: return 48;
    case Qt::Key_Backslash: return 49;
    case Qt::Key_Semicolon: return 51;
    case Qt::Key_Apostrophe: return 52;
    case Qt::Key_Comma: return 54;
    case Qt::Key_Period: return 55;
    case Qt::Key_Slash: return 56;
    case Qt::Key_Insert: return 73;
    case Qt::Key_Home: return 74;
    case Qt::Key_PageUp: return 75;
    case Qt::Key_Delete: return 76;
    case Qt::Key_End: return 77;
    case Qt::Key_PageDown: return 78;
    case Qt::Key_Right: return 79;
    case Qt::Key_Left: return 80;
    case Qt::Key_Down: return 81;
    case Qt::Key_Up: return 82;
    case Qt::Key_Control: return 224;
    case Qt::Key_Shift: return 225;
    case Qt::Key_Alt: return 226;
    default: return 0;
    }
}

QVariantMap SettingsModel::snapshot() const
{
    QVariantMap map;
    for (const QString &key : m_settings.allKeys())
        map.insert(key, m_settings.value(key));
    return map;
}

void SettingsModel::restore(const QVariantMap &snap)
{
    m_settings.clear();
    for (auto it = snap.constBegin(); it != snap.constEnd(); ++it)
        m_settings.setValue(it.key(), it.value());
    m_settings.sync();

    m_romDirectory = m_settings.value("romDirectory", "").toString();
    m_videoPlugin = m_settings.value("videoPlugin", "").toString();
    m_autoScanOnStartup = m_settings.value("autoScanOnStartup", true).toBool();
    m_theme = m_settings.value("theme", "Dark").toString();

    emit romDirectoryChanged();
    emit videoPluginChanged();
    emit autoScanOnStartupChanged();
    emit themeChanged();
    for (int i = 0; i < PlayerCount; ++i)
        emit playerChanged(i);
}

bool SettingsModel::writeMupenConfig(const QString &baseCfgPath, const QString &outPath,
                                     const QString &gameId) const
{
    QFile base(baseCfgPath);
    if (!base.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "[Input] 读不到基准配置:" << baseCfgPath;
        return false;
    }
    const QStringList lines = QString::fromUtf8(base.readAll()).split('\n');
    base.close();

    // 去掉旧的 [Input-SDL-ControlN] 段
    QStringList kept;
    bool skipping = false;
    static const QRegularExpression sectionRe(QStringLiteral(R"(^\[(.*)\]\s*$)"));
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.startsWith('[')) {
            const auto m = sectionRe.match(trimmed);
            const QString name = m.hasMatch() ? m.captured(1) : QString();
            skipping = name.startsWith("Input-SDL-Control");
        }
        if (!skipping) kept << line;
    }

    QString out = kept.join('\n');
    if (!out.endsWith('\n')) out += '\n';

    for (int p = 0; p < PlayerCount; ++p) {
        const QString device = playerDevice(p);
        const bool keyboard = (device == "keyboard");

        const auto val = [this, p](const QString &action) -> QString {
            const QString v = binding(p, action);
            if (v.startsWith("k:")) {
                const int sc = qtKeyToScancode(v.mid(2).toInt());
                return sc > 0 ? QStringLiteral("key(%1)").arg(sc) : QString();
            }
            return v;
        };

        out += QStringLiteral("\n[Input-SDL-Control%1]\n").arg(p + 1);
        // 这两行必须写：input 插件会把缺 version 的段判为“不兼容”并整段清空，
        // 清空后就退回 InputAutoCfg.ini 的自动配置（我们写的映射、Rumble Pak 全部失效）。
        // mode 0 = 完全手动，使用下面这些映射。
        out += "version = 2.000000\n";
        out += "mode = 0\n";
        out += "plugged = True\n";
        out += "mouse = False\n";
        out += QStringLiteral("device = %1\n").arg(keyboard ? -1 : playerPad(p));
        // 1=None 2=Mem pak 4=Transfer pak 5=Rumble pak（要震动必须选 Rumble Pak）
        // 这个游戏单独指定过扩展包就用它（比如 Bug's Life 必须 Memory Pak）
        int pak = gamePak(gameId);
        if (pak < 0) pak = playerPak(p);
        out += QStringLiteral("plugin = %1\n").arg(pak);

        const QStringList direct = {"DPad U", "DPad D", "DPad L", "DPad R",
                                    "Start", "Z Trig", "B Button", "A Button",
                                    "C Button U", "C Button D", "C Button L", "C Button R",
                                    "L Trig", "R Trig"};
        for (const QString &a : direct) {
            const QString v = val(a);
            if (!v.isEmpty()) out += QStringLiteral("%1 = %2\n").arg(a, v);
        }

        // mupen 的轴是 "key(左,右)" / "axis(0-,0+)" 这种一次写两个的格式
        const auto axisPair = [](const QString &neg, const QString &pos) -> QString {
            if (neg.startsWith("key(") && pos.startsWith("key("))
                return QStringLiteral("key(%1,%2)")
                        .arg(neg.mid(4).chopped(1), pos.mid(4).chopped(1));
            if (neg.startsWith("axis(") && pos.startsWith("axis("))
                return QStringLiteral("axis(%1,%2)")
                        .arg(neg.mid(5).chopped(1), pos.mid(5).chopped(1));
            return QString();
        };

        const QString xAxis = axisPair(val("Stick L"), val("Stick R"));
        const QString yAxis = axisPair(val("Stick U"), val("Stick D"));
        if (!xAxis.isEmpty()) out += QStringLiteral("X Axis = %1\n").arg(xAxis);
        if (!yAxis.isEmpty()) out += QStringLiteral("Y Axis = %1\n").arg(yAxis);
    }

    QSaveFile f(outPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "[Input] 写不了配置:" << outPath;
        return false;
    }
    f.write(out.toUtf8());
    if (!f.commit()) {
        qWarning() << "[Input] 保存配置失败:" << outPath;
        return false;
    }
    qDebug() << "[Input] 已写入 mupen 配置:" << outPath;
    return true;
}
