// src/backend/gamepadmanager.cpp
#include "gamepadmanager.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QDebug>
#include <QHash>

// ---- SDL2 里我们用到的最小 ABI（不依赖 SDL 头文件）----
namespace {
constexpr quint32 SDL_INIT_JOYSTICK       = 0x00000200u;
constexpr quint32 SDL_INIT_GAMECONTROLLER = 0x00002000u;
constexpr quint32 SDL_INIT_EVENTS         = 0x00004000u;

constexpr quint32 SDL_JOYAXISMOTION     = 0x601;
constexpr quint32 SDL_JOYBUTTONDOWN     = 0x603;
constexpr quint32 SDL_JOYDEVICEADDED    = 0x605;
constexpr quint32 SDL_JOYDEVICEREMOVED  = 0x606;

struct SdlEvent {          // SDL_Event 是 56 字节的 union，type 在最前面
    quint32 type;
    quint8  pad[52];
};
struct SdlJoyButtonEvent { // SDL_JoyButtonEvent
    quint32 type;
    quint32 timestamp;
    qint32  which;
    quint8  button;
    quint8  state;
    quint8  padding1;
    quint8  padding2;
};
struct SdlJoyAxisEvent {   // SDL_JoyAxisEvent
    quint32 type;
    quint32 timestamp;
    qint32  which;
    quint8  axis;
    quint8  padding1, padding2, padding3;
    qint16  value;
    quint16 padding4;
};

constexpr int kAxisThreshold = 16000;
}

GamepadManager::GamepadManager(QObject *parent) : QObject(parent)
{
    m_pollTimer.setInterval(16);
    connect(&m_pollTimer, &QTimer::timeout, this, &GamepadManager::poll);
    refresh();
}

GamepadManager::~GamepadManager()
{
    if (m_pollTimer.isActive()) m_pollTimer.stop();
    if (m_rumblePad && p_SDL_JoystickClose) p_SDL_JoystickClose(m_rumblePad);
    if (m_sdlReady && p_SDL_Quit) p_SDL_Quit();
}

QString GamepadManager::sdlLibraryPath() const
{
    const QString appDir = QCoreApplication::applicationDirPath();
    const QStringList candidates = {
        appDir + "/../Resources/mupen64plus-bundle/Frameworks/libSDL2-2.0.0.dylib", // .app
        appDir + "/mupen64plus-bundle/Frameworks/libSDL2-2.0.0.dylib",              // 开发目录
        appDir + "/../resources/mupen64plus-bundle/Frameworks/libSDL2-2.0.0.dylib",
    };
    for (const QString &p : candidates)
        if (QFileInfo::exists(p)) return p;
    return QStringLiteral("libSDL2-2.0.0.dylib");   // 交给系统/已加载的库
}

bool GamepadManager::ensureSdl()
{
    if (m_sdlReady) return true;

    m_library.setFileName(sdlLibraryPath());
    if (!m_library.load()) {
        qWarning() << "[Gamepad] 无法加载 SDL2:" << m_library.errorString();
        return false;
    }

    p_SDL_Init = reinterpret_cast<int (*)(quint32)>(m_library.resolve("SDL_Init"));
    p_SDL_Quit = reinterpret_cast<void (*)()>(m_library.resolve("SDL_Quit"));
    p_SDL_NumJoysticks = reinterpret_cast<int (*)()>(m_library.resolve("SDL_NumJoysticks"));
    p_SDL_JoystickNameForIndex =
        reinterpret_cast<const char *(*)(int)>(m_library.resolve("SDL_JoystickNameForIndex"));
    p_SDL_JoystickGetDeviceInstanceID =
        reinterpret_cast<int (*)(int)>(m_library.resolve("SDL_JoystickGetDeviceInstanceID"));
    p_SDL_PollEvent = reinterpret_cast<int (*)(void *)>(m_library.resolve("SDL_PollEvent"));

    p_SDL_JoystickOpen = reinterpret_cast<void *(*)(int)>(m_library.resolve("SDL_JoystickOpen"));
    p_SDL_JoystickClose = reinterpret_cast<void (*)(void *)>(m_library.resolve("SDL_JoystickClose"));
    p_SDL_JoystickUpdate = reinterpret_cast<void (*)()>(m_library.resolve("SDL_JoystickUpdate"));
    p_SDL_JoystickNumButtons = reinterpret_cast<int (*)(void *)>(m_library.resolve("SDL_JoystickNumButtons"));
    p_SDL_JoystickNumAxes = reinterpret_cast<int (*)(void *)>(m_library.resolve("SDL_JoystickNumAxes"));
    p_SDL_JoystickGetButton = reinterpret_cast<quint8 (*)(void *, int)>(m_library.resolve("SDL_JoystickGetButton"));
    p_SDL_JoystickGetAxis = reinterpret_cast<qint16 (*)(void *, int)>(m_library.resolve("SDL_JoystickGetAxis"));
    p_SDL_GameControllerOpen = reinterpret_cast<void *(*)(int)>(m_library.resolve("SDL_GameControllerOpen"));
    p_SDL_GameControllerClose = reinterpret_cast<void (*)(void *)>(m_library.resolve("SDL_GameControllerClose"));
    p_SDL_IsGameController = reinterpret_cast<bool (*)(int)>(m_library.resolve("SDL_IsGameController"));
    p_SDL_GameControllerMapping = reinterpret_cast<char *(*)(void *)>(m_library.resolve("SDL_GameControllerMapping"));
    p_SDL_free = reinterpret_cast<void (*)(void *)>(m_library.resolve("SDL_free"));

    p_SDL_JoystickHasRumble = reinterpret_cast<bool (*)(void *)>(m_library.resolve("SDL_JoystickHasRumble"));
    p_SDL_JoystickRumble = reinterpret_cast<int (*)(void *, quint16, quint16, quint32)>(m_library.resolve("SDL_JoystickRumble"));

    if (!p_SDL_Init || !p_SDL_NumJoysticks || !p_SDL_PollEvent) {
        qWarning() << "[Gamepad] SDL2 缺少必要符号";
        return false;
    }

    if (p_SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        qWarning() << "[Gamepad] SDL_Init 失败";
        return false;
    }

    m_sdlReady = true;
    return true;
}

void GamepadManager::refresh()
{
    QVariantList list;

    if (ensureSdl() && p_SDL_NumJoysticks) {
        const int count = p_SDL_NumJoysticks();
        for (int i = 0; i < count; ++i) {
            const char *name = p_SDL_JoystickNameForIndex ? p_SDL_JoystickNameForIndex(i) : nullptr;
            QVariantMap dev;
            dev.insert("index", i);
            dev.insert("name", name ? QString::fromUtf8(name) : QStringLiteral("Gamepad %1").arg(i + 1));
            list.append(dev);
        }
    }

    m_devices = list;
    m_padDefaults.clear();
    emit devicesChanged();
}

QVariantMap GamepadManager::defaultsForPad(int padIndex)
{
    if (m_padDefaults.contains(padIndex))
        return m_padDefaults.value(padIndex);

    QVariantMap out;
    if (!ensureSdl() || !p_SDL_GameControllerOpen || !p_SDL_GameControllerMapping)
        return out;
    if (p_SDL_IsGameController && !p_SDL_IsGameController(padIndex))
        return out;

    void *ctrl = p_SDL_GameControllerOpen(padIndex);
    if (!ctrl) return out;

    char *mapStr = p_SDL_GameControllerMapping(ctrl);
    if (mapStr) {
        // "a:b1,b:b0,dpup:h0.1,leftx:a0,righttrigger:a5,..."
        QHash<QString, QString> kv;
        const QString map = QString::fromUtf8(mapStr);
        for (const QString &tok : map.split(',', Qt::SkipEmptyParts)) {
            const int c = tok.indexOf(':');
            if (c > 0) kv.insert(tok.left(c), tok.mid(c + 1));
        }

        const auto toButton = [&kv](const QString &key) -> QString {
            const QString v = kv.value(key);
            if (v.isEmpty()) return {};
            if (v.startsWith('b')) return QStringLiteral("button(%1)").arg(v.mid(1).toInt());
            if (v.startsWith('a')) return QStringLiteral("axis(%1+)").arg(v.mid(1).toInt());
            if (v.startsWith('h')) {                    // h0.1 = hat 0, up
                const QString h = v.mid(1);
                const int dot = h.indexOf('.');
                if (dot < 0) return {};
                const int hat = h.left(dot).toInt();
                const int mask = h.mid(dot + 1).toInt();
                const QString dir = (mask & 1) ? "up" : (mask & 2) ? "right"
                                    : (mask & 4) ? "down" : "left";
                return QStringLiteral("hat(%1 %2)").arg(hat).arg(dir);
            }
            return {};
        };

        const auto toAxis = [&](const QString &key, int dir) -> QString {
            const QString v = kv.value(key);
            if (v.isEmpty()) return {};
            const bool inverted = v.endsWith('~');
            const QString raw = inverted ? v.chopped(1) : v;
            if (!raw.startsWith('a'))
                return toButton(key);                    // 有的手柄把方向映射成按钮
            const int a = raw.mid(1).toInt();
            const int d = inverted ? -dir : dir;
            return QStringLiteral("axis(%1%2)").arg(a).arg(d > 0 ? '+' : '-');
        };

        out.insert("DPad U", toButton("dpup"));
        out.insert("DPad D", toButton("dpdown"));
        out.insert("DPad L", toButton("dpleft"));
        out.insert("DPad R", toButton("dpright"));
        out.insert("A Button", toButton("a"));
        out.insert("B Button", toButton("b"));
        out.insert("Start", toButton("start"));
        out.insert("Z Trig", toButton("rightshoulder"));
        out.insert("L Trig", toButton("leftshoulder"));
        out.insert("R Trig", toAxis("righttrigger", +1));
        out.insert("C Button U", toAxis("righty", -1));
        out.insert("C Button D", toAxis("righty", +1));
        out.insert("C Button L", toAxis("rightx", -1));
        out.insert("C Button R", toAxis("rightx", +1));
        out.insert("Stick U", toAxis("lefty", -1));
        out.insert("Stick D", toAxis("lefty", +1));
        out.insert("Stick L", toAxis("leftx", -1));
        out.insert("Stick R", toAxis("leftx", +1));
    }

    if (p_SDL_free) p_SDL_free(mapStr);
    if (p_SDL_GameControllerClose) p_SDL_GameControllerClose(ctrl);

    m_padDefaults.insert(padIndex, out);
    return out;
}

void GamepadManager::shutdown()
{
    stopCapture();                       // 关掉捕获用的句柄
    if (m_rumblePad && p_SDL_JoystickClose) {
        p_SDL_JoystickClose(m_rumblePad);
        m_rumblePad = nullptr;
    }
    if (m_sdlReady && p_SDL_Quit) p_SDL_Quit();
    m_sdlReady = false;
    m_padDefaults.clear();
    if (!m_devices.isEmpty()) {
        m_devices.clear();
        emit devicesChanged();
    }
    qDebug() << "[Gamepad] SDL 已释放，准备启动模拟器";
}

GamepadManager *GamepadManager::instance()
{
    static GamepadManager *inst = nullptr;
    if (!inst) inst = new GamepadManager();
    return inst;
}

bool GamepadManager::canRumble(int padIndex)
{
    if (!ensureSdl() || !p_SDL_JoystickHasRumble || !p_SDL_JoystickOpen)
        return false;
    void *joy = p_SDL_JoystickOpen(padIndex);
    if (!joy) return false;
    const bool ok = p_SDL_JoystickHasRumble(joy);
    if (p_SDL_JoystickClose) p_SDL_JoystickClose(joy);
    return ok;
}

bool GamepadManager::rumble(int padIndex, int strengthPercent, int durationMs)
{
    if (!ensureSdl() || !p_SDL_JoystickRumble || !p_SDL_JoystickOpen)
        return false;

    if (m_rumblePad && p_SDL_JoystickClose) {
        p_SDL_JoystickClose(m_rumblePad);
        m_rumblePad = nullptr;
    }

    m_rumblePad = p_SDL_JoystickOpen(padIndex);
    if (!m_rumblePad) {
        qWarning() << "[Gamepad] 震动失败：打不开手柄" << padIndex;
        return false;
    }

    const int pct = qBound(0, strengthPercent, 100);
    const quint16 strength = static_cast<quint16>(pct * 65535 / 100);
    const int rc = p_SDL_JoystickRumble(m_rumblePad, strength, strength,
                                        static_cast<quint32>(qMax(0, durationMs)));
    qDebug() << "[Gamepad] rumble pad" << padIndex << "strength" << pct << "% rc=" << rc;

    // 震动结束后把手柄句柄放掉，别一直占着（会影响 mupen64plus 里同一支手柄）
    QTimer::singleShot(durationMs + 200, this, [this]() {
        if (m_rumblePad && p_SDL_JoystickClose) {
            p_SDL_JoystickClose(m_rumblePad);
            m_rumblePad = nullptr;
        }
    });
    return rc == 0;
}

void GamepadManager::startCapture(int preferredPad)
{
    if (!ensureSdl()) return;
    m_preferredPad = preferredPad;

    // 捕获前先放开试震用的句柄
    if (m_rumblePad && p_SDL_JoystickClose) {
        p_SDL_JoystickClose(m_rumblePad);
        m_rumblePad = nullptr;
    }

    // 打开所有手柄：直接读状态，不依赖 SDL 事件是否送达
    if (m_openPads.isEmpty() && p_SDL_JoystickOpen && p_SDL_NumJoysticks) {
        const int count = p_SDL_NumJoysticks();
        for (int i = 0; i < count; ++i) {
            void *joy = p_SDL_JoystickOpen(i);
            if (joy) {
                m_openPads.append(joy);
                qDebug() << "[Gamepad] opened joystick" << i
                         << "buttons=" << (p_SDL_JoystickNumButtons ? p_SDL_JoystickNumButtons(joy) : -1)
                         << "axes=" << (p_SDL_JoystickNumAxes ? p_SDL_JoystickNumAxes(joy) : -1);
            }
        }
    }

    if (!m_capturing) {
        m_capturing = true;
        emit capturingChanged();
    }
    m_pollTimer.start();
    qDebug() << "[Gamepad] capture started, pads:" << m_openPads.size();
}

void GamepadManager::stopCapture()
{
    if (m_pollTimer.isActive()) m_pollTimer.stop();

    for (void *joy : m_openPads)
        if (p_SDL_JoystickClose) p_SDL_JoystickClose(joy);
    m_openPads.clear();

    if (m_capturing) {
        m_capturing = false;
        emit capturingChanged();
    }
}

void GamepadManager::poll()
{
    if (!m_capturing) return;
    if (p_SDL_JoystickUpdate) p_SDL_JoystickUpdate();

    QVector<int> order;
    if (m_preferredPad >= 0 && m_preferredPad < m_openPads.size())
        order.append(m_preferredPad);
    for (int i = 0; i < m_openPads.size(); ++i)
        if (i != m_preferredPad) order.append(i);

    for (int padIndex : order) {
        void *joy = m_openPads.at(padIndex);
        if (!joy) continue;

        const int buttons = p_SDL_JoystickNumButtons ? p_SDL_JoystickNumButtons(joy) : 0;
        for (int b = 0; b < buttons; ++b) {
            if (p_SDL_JoystickGetButton && p_SDL_JoystickGetButton(joy, b)) {
                qDebug() << "[Gamepad] captured button" << b << "on pad" << padIndex;
                stopCapture();
                emit captured(padIndex, QStringLiteral("button(%1)").arg(b));
                return;
            }
        }

        const int axes = p_SDL_JoystickNumAxes ? p_SDL_JoystickNumAxes(joy) : 0;
        for (int a = 0; a < axes; ++a) {
            const int v = p_SDL_JoystickGetAxis ? p_SDL_JoystickGetAxis(joy, a) : 0;
            if (v > kAxisThreshold || v < -kAxisThreshold) {
                qDebug() << "[Gamepad] captured axis" << a << v;
                stopCapture();
                emit captured(padIndex, QStringLiteral("axis(%1%2)").arg(a).arg(v > 0 ? "+" : "-"));
                return;
            }
        }
    }

    // 顺便把插拔也同步一下（不打断捕获）
    if (p_SDL_PollEvent) {
        SdlEvent ev;
        while (p_SDL_PollEvent(&ev)) {
            if (ev.type == SDL_JOYDEVICEADDED || ev.type == SDL_JOYDEVICEREMOVED)
                refresh();
        }
    }
}
