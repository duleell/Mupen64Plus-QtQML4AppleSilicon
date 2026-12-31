#include "emulatorhandler.h"
#include "settingsmodel.h"
#include "rommodel.h"
#include "CoverManager.h"
#include "gamepadmanager.h"
#include <QSortFilterProxyModel>

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <cstdio>

// 只保留必要的三行日志：
//   [Gamepad] ...            启动器放开/初始化手柄时的状态
//   Input: ...               mupen64plus 输入插件的实际接管情况
// 其余 qDebug / console.log / qWarning 一律不打印。
static void filteredMessageHandler(QtMsgType type, const QMessageLogContext &, const QString &msg)
{
    const bool keep = (type == QtFatalMsg)
            || msg.contains(QStringLiteral("[Gamepad]"))
            || msg.startsWith(QStringLiteral("Input:"))
            || msg.contains(QStringLiteral("Couldn't open joystick"));
    if (!keep)
        return;

    std::fputs(qPrintable(msg), stderr);
    std::fputc('\n', stderr);
    std::fflush(stderr);
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);

    qInstallMessageHandler(filteredMessageHandler);

    app.setOrganizationName("Mupen64PlusQt");
    app.setApplicationName("Mupen64PlusQtQML");

    QQmlApplicationEngine engine;

    // 1. 注册 RomModel 类型，让 QML 识别它
    // 这样 QML 中的 "RomModel { id: romModel }" 才能生效
    qmlRegisterType<RomModel>("Mupen64PlusQtQML", 1, 0, "RomModel");
    qmlRegisterType<QSortFilterProxyModel>("QtQuick.Config", 1, 0, "SortProxyModel");
    qmlRegisterSingletonInstance("com.lijun.mupen64", 1, 0, "CoverManager", CoverManager::instance());

    // 1. 获取 C++ 单例实例（假设你已在类里实现了 instance()）
    EmulatorHandler *handler = EmulatorHandler::instance(&app);

    // 2. 现代注册：让 QML 认识 EmulatorHandler
    qmlRegisterSingletonInstance("Mupen64PlusQtQML", 1, 0, "EmulatorHandler", handler);
    qmlRegisterSingletonInstance("Mupen64PlusQtQML", 1, 0, "SettingsModel", SettingsModel::instance());
    qmlRegisterSingletonInstance("Mupen64PlusQtQML", 1, 0, "GamepadManager", GamepadManager::instance());


    // 3. 加载 QML 模块
    engine.loadFromModule("Mupen64PlusQtQML", "Main");

    if (engine.rootObjects().isEmpty())
        return -1;

    return app.exec();
}
