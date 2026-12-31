// src/models/settingsmodel.h
#ifndef SETTINGSMODEL_H
#define SETTINGSMODEL_H

#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QVariantMap>
#include <QtQml>

// 4 个玩家（端口 1..4）的输入配置：
//   device  : "keyboard" / "wired" / "bluetooth"
//   pad     : SDL 手柄序号
//   binding : 每个动作一个字符串
//             "k:<Qt按键码>"  键盘
//             "button(3)" / "axis(0-)"  手柄
class SettingsModel : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString romDirectory READ romDirectory WRITE setRomDirectory NOTIFY romDirectoryChanged)
    Q_PROPERTY(QString videoPlugin READ videoPlugin WRITE setVideoPlugin NOTIFY videoPluginChanged)
    Q_PROPERTY(bool autoScanOnStartup READ autoScanOnStartup WRITE setAutoScanOnStartup NOTIFY autoScanOnStartupChanged)
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)

public:
    explicit SettingsModel(QObject *parent = nullptr);

    static constexpr int PlayerCount = 4;

    // 通用设置
    QString romDirectory() const { return m_romDirectory; }
    QString videoPlugin() const { return m_videoPlugin; }
    bool autoScanOnStartup() const { return m_autoScanOnStartup; }
    QString theme() const { return m_theme; }

    Q_INVOKABLE void setRomDirectory(const QString &path);
    Q_INVOKABLE void setVideoPlugin(const QString &plugin);
    Q_INVOKABLE void setAutoScanOnStartup(bool autoScan);
    Q_INVOKABLE void setTheme(const QString &theme);

    // --- 输入（4 个玩家）---
    Q_INVOKABLE QStringList actions() const;                    // 18 个动作名
    Q_INVOKABLE QString playerDevice(int player) const;         // keyboard / wired / bluetooth
    Q_INVOKABLE void setPlayerDevice(int player, const QString &device);
    Q_INVOKABLE int playerPad(int player) const;
    Q_INVOKABLE void setPlayerPad(int player, int padIndex);

    // 手柄扩展包：1=None 2=Memory Pak 5=Rumble Pak（mupen64plus-input-sdl 的 plugin 参数）
    Q_INVOKABLE int playerPak(int player) const;
    Q_INVOKABLE void setPlayerPak(int player, int pak);

    // 单个游戏的扩展包覆盖：-1 表示跟随玩家设置
    // 有些游戏（如 Bug's Life）必须插 Controller Pak 才能存档
    Q_INVOKABLE int gamePak(const QString &gameId) const;
    Q_INVOKABLE void setGamePak(const QString &gameId, int pak);

    Q_INVOKABLE QString binding(int player, const QString &action) const;
    Q_INVOKABLE void setBinding(int player, const QString &action, const QString &value);
    Q_INVOKABLE QString bindingLabel(int player, const QString &action) const;
    Q_INVOKABLE void resetPlayer(int player);

    // 打开设置页时记一份，点“取消”时整体还原
    Q_INVOKABLE QVariantMap snapshot() const;
    Q_INVOKABLE void restore(const QVariantMap &snap);

    // 生成 mupen64plus.cfg（在 baseCfg 基础上替换 [Input-SDL-Control1..4]）
    Q_INVOKABLE bool writeMupenConfig(const QString &baseCfgPath, const QString &outPath,
                                     const QString &gameId = QString()) const;

    // Qt 按键 -> SDL scancode（mupen 的 key(...) 用的是 scancode）
    static int qtKeyToScancode(int qtKey);

    static SettingsModel* instance() {
        static SettingsModel* _instance = nullptr;
        if (!_instance) _instance = new SettingsModel();
        return _instance;
    }

signals:
    void romDirectoryChanged();
    void videoPluginChanged();
    void autoScanOnStartupChanged();
    void themeChanged();
    void playerChanged(int player);

private:
    QString defaultBinding(int player, const QString &action) const;
    QString sectionHeader(int player) const { return QStringLiteral("Input-SDL-Control%1").arg(player + 1); }

    QSettings m_settings;
    QString m_romDirectory;
    QString m_videoPlugin;
    bool m_autoScanOnStartup = true;
    QString m_theme = "Dark";
};

#endif // SETTINGSMODEL_H
