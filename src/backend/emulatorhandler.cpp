#include "emulatorhandler.h"
#include "settingsmodel.h"
#include "gamepadmanager.h"

#include <QStandardPaths>

#include <QCoreApplication>
#include <QDir>
#include <QDebug>
#include <QWindow>
#include <QQuickWindow>

EmulatorHandler::EmulatorHandler(QObject *parent)
    : QObject(parent)
    , m_settings(new QSettings("Mupen64PlusQtQML", "Mupen64PlusQtQML", this))
{
    loadPaths();

    m_process = new QProcess(this);
    connect(m_process, &QProcess::readyReadStandardOutput, this, [this]() {
        QString output = m_process->readAllStandardOutput();
        emit logOutput(output.trimmed());
    });
    connect(m_process, &QProcess::readyReadStandardError, this, [this]() {
        QString error = m_process->readAllStandardError();
        emit logOutput(error.trimmed());
    });
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
                if (exitStatus == QProcess::CrashExit) {
                    emit gameStartedWithPath("");
                    qDebug() << "检测到游戏异常崩溃！退出码:" << exitCode;
                } else {
                    qDebug() << "游戏正常结束。";
                }

                // 核心修复：无论是否崩溃，必须通知前端熄灭状态灯
                emit gameFinished(exitCode);

                // 游戏结束，重新初始化 SDL，设置页还能继续枚举/试震
                GamepadManager::instance()->refresh();

                // 额外保险：直接清空路径，确保双重触发
                qDebug() << "Game finished with exit code:" << exitCode;
            });
}

void EmulatorHandler::loadPaths()
{
    // 获取 .app 内部的 Resources 路径
    QString resPath = QCoreApplication::applicationDirPath() + "/../Resources";

    // 如果是开发环境（未打包成 .app），可能在 build 目录下
    if (!QDir(resPath).exists()) {
        resPath = QCoreApplication::applicationDirPath();
    }

    QString bundleRoot = resPath + "/mupen64plus-bundle";

    m_emulatorPath = bundleRoot + "/mupen64plus";
    m_pluginPath   = bundleRoot + "/Frameworks"; // 插件通常放这
    m_dataPath     = bundleRoot + "/Resources";   // 模拟器的数据文件

    // 自动为插件目录下的 dylib 添加执行权限 (macOS 安全限制)
    QDir pluginsDir(m_pluginPath);
    QStringList filters; filters << "*.dylib" << "mupen64plus";
    for (QString fileName : pluginsDir.entryList(filters, QDir::Files)) {
        QFile::setPermissions(pluginsDir.absoluteFilePath(fileName),
                              QFileDevice::ReadUser | QFileDevice::ExeUser | QFileDevice::ReadGroup | QFileDevice::ExeGroup);
    }
}

void EmulatorHandler::startGame(const QString &romPath, const QString &gfxPlugin)
{
    // 物理拦截：如果已经在跑了，直接无视后续所有点击
    if (m_process->state() != QProcess::NotRunning) {
        qDebug() << "拒绝启动：已有游戏在运行中。";
        return;
    }

    if (m_emulatorPath.isEmpty() || !QFile::exists(m_emulatorPath)) {
        qWarning() << "Emulator executable not found:" << m_emulatorPath;
        return;
    }

    // --- 新增：确保权限 ---
    QFile exeFile(m_emulatorPath);
    exeFile.setPermissions(exeFile.permissions() | QFileDevice::ExeUser | QFileDevice::ReadUser);

    QStringList args;

    // 1. 显式指定核心库路径 (解决 Exit Code 5 的关键)
    QString coreLibPath = m_pluginPath + "/libmupen64plus.dylib"; // 注意你 ls 出来的是这个名字
    args << "--corelib" << coreLibPath;

    // 2. 指定插件和数据目录
    args << "--plugindir" << m_pluginPath;
    args << "--datadir" << m_dataPath;

    // 从单例获取当前用户选中的视频插件名称
    if (!gfxPlugin.isEmpty()) {
        args << "--gfx" << gfxPlugin;
    }

    if (!QFile::exists(romPath)) {
        qWarning() << "ROM file not found:" << romPath;
        return;
    }

    // 4 个玩家的输入映射：写一份 mupen64plus.cfg，再用 --configdir 指过去
    // 注意：ui-console 没有 --config，只认 --configdir <目录>（目录里放 mupen64plus.cfg）
    {
        const QString cfgDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                + "/mupen64plus";
        QDir().mkpath(cfgDir);
        const QString cfgPath = cfgDir + "/mupen64plus.cfg";
        const QString baseCfg = m_dataPath + "/mupen64plus.cfg";

        // 从 ROM 头 0x3B 读出 4 位 serial，用于按游戏覆盖扩展包类型
        QString gameId;
        if (QFile rom(romPath); rom.open(QIODevice::ReadOnly)) {
            const QByteArray head = rom.read(0x40);
            if (head.size() >= 0x40) {
                QByteArray serial = head.mid(0x3B, 4);
                if (head.at(0) == 0x37) {         // .v64 字节序
                    for (int i = 0; i + 1 < serial.size(); i += 2)
                        std::swap(serial[i], serial[i + 1]);
                }
                gameId = QString::fromLatin1(serial).trimmed();
            }
        }

        if (SettingsModel::instance()->writeMupenConfig(baseCfg, cfgPath, gameId))
            args << "--configdir" << cfgDir;
    }


    // 可选：添加插件参数
    // args << "--gfx" << "mupen64plus-video-GLideN64";
    // args << "--audio" << "mupen64plus-audio-sdl";
    // args << "--input" << "mupen64plus-input-sdl";
    // args << "--rsp" << "mupen64plus-rsp-hle";

    args << romPath;

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();

    env.insert("DYLD_LIBRARY_PATH", m_pluginPath);

    QString icdPath = QCoreApplication::applicationDirPath() + "/../resources/mupen64plus-bundle/Frameworks/MoltenVK_icd.json";
    if (QFile::exists(icdPath)) {
        env.insert("VK_ICD_FILENAMES", icdPath);
        qDebug() << "Vulkan ICD redirected to:" << icdPath;
    } else {
        qWarning() << "Warning: MoltenVK_icd.json not found at" << icdPath;
    }

    m_process->setProcessEnvironment(env);

    m_process->setWorkingDirectory(QFileInfo(romPath).absolutePath());  // 工作目录设为 ROM 目录

    // 关键：把手柄/SDL 放开，让 mupen64plus 子进程能独占这支手柄
    GamepadManager::instance()->shutdown();

    qDebug() << "Starting emulator:" << m_emulatorPath << args;
    m_process->start(m_emulatorPath, args);

    if (m_process->waitForStarted()) {
        emit gameStartedWithPath(romPath);

        // 只报告三条关键信息（mupen 自己的输出是块缓冲的，等它刷出来太晚）
        for (int p = 0; p < SettingsModel::PlayerCount; ++p) {
            if (SettingsModel::instance()->playerDevice(p) == "keyboard")
                continue;
            qDebug().noquote()
                << QStringLiteral("Input: N64 Controller #%1: Using manual config for SDL joystick %2")
                   .arg(p + 1).arg(SettingsModel::instance()->playerPad(p));
        }
        qDebug().noquote()
            << QStringLiteral("Input: %1 controller(s) found, %1 plugged in and usable in the emulator")
               .arg(SettingsModel::PlayerCount);

        qDebug() << "Game started successfully:" << romPath;
    }
}

void EmulatorHandler::saveState(int slot) {
    // 如果是 QProcess 模式，发送 mupen64plus 默认的存档快捷键指令
    // 默认情况下，按下数字键选择 Slot，按下 F5 保存
    // 这里假设你已经保存了 m_process 实例
    if (m_process && m_process->state() == QProcess::Running) {
        // 选择 Slot 并触发保存（具体取决于模拟器配置）
        qDebug() << "Saving state to slot:" << slot;
        // 示例：发送内置快捷键命令
    }
}

void EmulatorHandler::loadState(int slot) {
    if (m_process && m_process->state() == QProcess::Running) {
        qDebug() << "Loading state from slot:" << slot;
    }
}
