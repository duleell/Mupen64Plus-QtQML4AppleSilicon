#include <QGuiApplication>
#include <QDir>

QString getResourcesBasePath()
{
    QDir bundleDir = QDir(QGuiApplication::applicationDirPath() + "/../Resources");
    return QString("file://") + bundleDir.absolutePath() + QDir::separator();
}
