#ifndef EMULATORHANDLER_H
#define EMULATORHANDLER_H

#include <QObject>
#include <QProcess>
#include <QSettings>
#include <QtQml>
#include <QWindow>
#include <QQuickItem>

class EmulatorHandler : public QObject
{
    Q_OBJECT
    QML_SINGLETON // 声明为单例，避免多次启动模拟器进程
    QML_ELEMENT
    Q_PROPERTY(QString emulatorPath READ emulatorPath NOTIFY emulatorPathChanged)
    Q_PROPERTY(QString pluginPath READ pluginPath NOTIFY pluginPathChanged)
    Q_PROPERTY(QString dataPath READ dataPath NOTIFY dataPathChanged)
    Q_PROPERTY(QString configPath READ configPath NOTIFY configPathChanged)

public:
    explicit EmulatorHandler(QObject *parent = nullptr);

    // QML 可调用的启动游戏函数
    Q_INVOKABLE void startGame(const QString &romPath, const QString &gfxPlugin);
    // slot 为存档位，通常 0-9
    Q_INVOKABLE void saveState(int slot = 0);
    Q_INVOKABLE void loadState(int slot = 0);

    // 路径 getter（QML 可绑定显示）
    QString emulatorPath() const { return m_emulatorPath; }
    QString pluginPath() const { return m_pluginPath; }
    QString dataPath() const { return m_dataPath; }
    QString configPath() const { return m_configPath; }

    static EmulatorHandler* instance(QObject *parent = nullptr) {
        static EmulatorHandler* _instance = nullptr;
        if (!_instance) {
            _instance = new EmulatorHandler(parent);
        }
        return _instance;
    }


signals:
    void emulatorPathChanged();
    void pluginPathChanged();
    void dataPathChanged();
    void configPathChanged();
    void gameStarted();
    void gameFinished(int exitCode);
    void logOutput(const QString &line);
    void gameStartedWithPath(QString path);

private:
    void loadPaths();           // 加载路径（优先内置）

    QString m_emulatorPath;
    QString m_pluginPath;
    QString m_dataPath;
    QString m_configPath;

    QProcess *m_process = nullptr;
    QSettings *m_settings = nullptr;   
};

#endif // EMULATORHANDLER_H
