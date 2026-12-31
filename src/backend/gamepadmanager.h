// src/backend/gamepadmanager.h
#ifndef GAMEPADMANAGER_H
#define GAMEPADMANAGER_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QLibrary>
#include <QTimer>
#include <QVector>
#include <QHash>
#include <QtQml>

// 负责：枚举 SDL 手柄（有线/蓝牙都一样），以及“按一下手柄按键”的捕获。
// SDL2 用 QLibrary 动态加载，不引入编译期依赖（bundle 里已经带了 libSDL2）。
class GamepadManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(bool capturing READ capturing NOTIFY capturingChanged)

public:
    explicit GamepadManager(QObject *parent = nullptr);
    ~GamepadManager() override;

    QVariantList devices() const { return m_devices; }
    bool capturing() const { return m_capturing; }

    Q_INVOKABLE void refresh();

    // 开始捕获下一个手柄输入（按钮或摇杆方向），捕获到会发 captured()
    Q_INVOKABLE void startCapture(int preferredPad = -1);

    // 按 SDL 的 gamecontroller 绑定，给这支手柄算出真实的按键/轴映射
    // 返回 { 动作名 -> "button(1)" / "axis(0-)" / "hat(0 up)" }，打不开手柄时返回空
    Q_INVOKABLE QVariantMap defaultsForPad(int padIndex);

    static GamepadManager *instance();

    // 启动游戏前必须放开 SDL / 手柄句柄，否则 mupen64plus 子进程可能打不开同一支手柄
    Q_INVOKABLE void shutdown();

    // 震动（试震用；游戏里的震动由 mupen64plus 的 Rumble Pak 负责）
    Q_INVOKABLE bool canRumble(int padIndex);
    Q_INVOKABLE bool rumble(int padIndex, int strengthPercent = 80, int durationMs = 400);
    Q_INVOKABLE void stopCapture();

signals:
    void devicesChanged();
    void capturingChanged();
    // binding 形如 "button(3)" / "axis(0+)" / "axis(2-)"
    void captured(int deviceIndex, const QString &binding);

private:
    bool ensureSdl();
    QString sdlLibraryPath() const;
    void poll();

    QLibrary m_library;
    bool m_sdlReady = false;
    bool m_capturing = false;
    QVariantList m_devices;
    QTimer m_pollTimer;

    // SDL 函数指针
    int  (*p_SDL_Init)(quint32) = nullptr;
    void (*p_SDL_Quit)() = nullptr;
    int  (*p_SDL_NumJoysticks)() = nullptr;
    const char *(*p_SDL_JoystickNameForIndex)(int) = nullptr;
    int  (*p_SDL_JoystickGetDeviceInstanceID)(int) = nullptr;
    int  (*p_SDL_PollEvent)(void *) = nullptr;

    // 直接轮询手柄状态（不依赖 SDL 事件队列，后台/焦点问题都不影响）
    void *(*p_SDL_JoystickOpen)(int) = nullptr;
    void  (*p_SDL_JoystickClose)(void *) = nullptr;
    void  (*p_SDL_JoystickUpdate)() = nullptr;
    int   (*p_SDL_JoystickNumButtons)(void *) = nullptr;
    int   (*p_SDL_JoystickNumAxes)(void *) = nullptr;
    quint8(*p_SDL_JoystickGetButton)(void *, int) = nullptr;
    qint16(*p_SDL_JoystickGetAxis)(void *, int) = nullptr;

    // SDL gamecontroller 相关
    void *(*p_SDL_GameControllerOpen)(int) = nullptr;
    void  (*p_SDL_GameControllerClose)(void *) = nullptr;
    bool  (*p_SDL_IsGameController)(int) = nullptr;
    char *(*p_SDL_GameControllerMapping)(void *) = nullptr;
    void  (*p_SDL_free)(void *) = nullptr;

    bool (*p_SDL_JoystickHasRumble)(void *) = nullptr;
    int  (*p_SDL_JoystickRumble)(void *, quint16, quint16, quint32) = nullptr;
    void *m_rumblePad = nullptr;

    QVector<void *> m_openPads;
    QHash<int, QVariantMap> m_padDefaults;
    int m_preferredPad = -1;
};

#endif // GAMEPADMANAGER_H
