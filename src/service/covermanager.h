#ifndef COVERMANAGER_H
#define COVERMANAGER_H

#include <QObject>
#include <QString>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QStringList>
#include "rominfo.h"

class CoverManager : public QObject {
    Q_OBJECT
public:
    // 获取单例实例
    static CoverManager* instance();

    // 拼凑 GitHub 下载地址
    static QString buildGitHubUrl(const QString &displayName);

    // 获取本地缓存路径
    static QString getLocalCachePath(const QString &gameId);

    // 获取封面路径（可能是本地 file:// 或 远程 http://）
    static QString getCoverPath(const RomInfo &info);

    // 核心下载函数（现在是非静态的，因为它要发射信号）
    void downloadAndSave(const QString &url, const QString &gameId);

    // 用英文显示名下载封面：内部会依次尝试多个镜像（jsDelivr / ghfast 代理）
    void downloadForGame(const QString &displayName, const QString &gameId);

    // 供 QML 调用：传入本地文件路径和游戏的 fullGameId
    Q_INVOKABLE void setCustomCover(const QString &sourceFilePath, const QString &gameId);

signals:
    // 下载完成信号：通知 RomModel 刷新 UI
    void coverDownloaded(QString gameId, QString localPath);

private:
    explicit CoverManager(QObject *parent = nullptr);

    // 逐个镜像重试；urls 为空表示全部失败
    void startDownload(const QStringList &urls, const QString &gameId, const QString &displayName);
    QNetworkAccessManager *manager;

    // 修复未定义错误：在这里定义常量
    static constexpr const char* IMAGE_MIRROR_URL =
        "https://cdn.jsdelivr.net/gh/libretro-thumbnails/Nintendo_-_Nintendo_64@master/Named_Boxarts/";
};

#endif // COVERMANAGER_H
