#include "CoverManager.h"
#include <QStandardPaths>
#include <rommapper.h>
#include <QDir>
#include <QFile>
#include <QUrl>
#include <QTextStream>
#include <QDebug>

CoverManager::CoverManager(QObject *parent) : QObject(parent) {
    manager = new QNetworkAccessManager(this);
}

CoverManager* CoverManager::instance() {
    static CoverManager* inst = new CoverManager();
    return inst;
}

QString CoverManager::getLocalCachePath(const QString &gameId) {
    QString root = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    QString cacheDir = root + "/covers";

    QDir dir(cacheDir);
    if (!dir.exists()) dir.mkpath(".");

    qDebug() << "cachePath: " << cacheDir + "/" + gameId + ".png";

    return cacheDir + "/" + gameId + ".png";
}

QString CoverManager::buildGitHubUrl(const QString &displayName) {
    // 在构造 URL 前，先去映射表里查一下有没有特殊的“封面名”
    QString finalName = RomMapper::getCoverFileName(displayName);

    // 使用 jsDelivr 镜像

    qDebug() << "GitHubUrl: " << QString("%1%2").arg(IMAGE_MIRROR_URL).arg(QUrl::toPercentEncoding(finalName));

    return QString("%1%2").arg(IMAGE_MIRROR_URL).arg(QUrl::toPercentEncoding(finalName));
}

namespace {

// 封面镜像。按顺序尝试，前一个失败就换下一个。
// 说明：cdn.jsdelivr.net 命中缓存时很快，但未命中会 301 到 raw.githubusercontent.com
// （国内基本连不上），所以后面跟一个 GitHub 反向代理兜底。
const char *const kCoverMirrors[] = {
    "https://cdn.jsdelivr.net/gh/libretro-thumbnails/Nintendo_-_Nintendo_64@master/Named_Boxarts/",
    "https://ghfast.top/https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Nintendo_64/master/Named_Boxarts/",
    "https://gcore.jsdelivr.net/gh/libretro-thumbnails/Nintendo_-_Nintendo_64@master/Named_Boxarts/",
};

QStringList coverUrlsFor(const QString &displayName, const QString &gameId)
{
    const QString gameCode = gameId.size() >= 4 ? gameId.mid(1, 2) : QString();
    const QString region = gameId.size() >= 4 ? gameId.mid(3, 1) : QString();

    // 候选名可能不止一个：DAT 原名、去掉语言/GameCube 等括号组的简化名、游戏代码反查名
    const QStringList candidates = RomMapper::coverCandidates(displayName, gameCode, region);

    QStringList urls;
    for (const QString &candidate : candidates) {
        // 先查特殊封面名映射（如 Dinosaur Planet 的日期后缀）
        const QString finalName = RomMapper::getCoverFileName(candidate);
        const QString encoded = QString::fromLatin1(QUrl::toPercentEncoding(finalName));
        for (const char *base : kCoverMirrors)
            urls << QString::fromLatin1(base) + encoded;
    }
    return urls;
}

} // namespace

void CoverManager::downloadForGame(const QString &displayName, const QString &gameId)
{
    startDownload(coverUrlsFor(displayName, gameId), gameId, displayName);
}

void CoverManager::downloadAndSave(const QString &url, const QString &gameId)
{
    startDownload(QStringList{url}, gameId, QString());
}

void CoverManager::startDownload(const QStringList &urls, const QString &gameId, const QString &displayName)
{
    if (urls.isEmpty()) {
        qDebug() << "Cover not found or error for:" << gameId;
        emit coverDownloaded(gameId, "qrc:/qt/qml/Mupen64PlusQtQML/resources/images/not-found.png");
        return;
    }

    const QString url = urls.first();
    const QStringList rest = urls.mid(1);

    QNetworkRequest request{QUrl(url)};
    request.setTransferTimeout(10000);   // 别让 raw.githubusercontent 一直卡着
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = manager->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, rest, gameId, displayName, url]() {
        const bool ok = (reply->error() == QNetworkReply::NoError);
        const QString errText = reply->errorString();
        const QByteArray data = reply->readAll();
        reply->deleteLater();

        // 1. 真图片
        if (ok && data.startsWith("\x89PNG")) {
            const QString savePath = getLocalCachePath(gameId);
            QFile file(savePath);
            if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                file.write(data);
                file.close();
                emit coverDownloaded(gameId, "file:///" + savePath);
                return;
            }
        }

        // 2. 文本形式的“另见”文件（内容是一个 .png 名字）
        if (ok && data.size() < 256 && data.contains(".png")
            && !data.contains(' ') && !data.contains("http")) {
            QString linkedName = QString::fromUtf8(data).trimmed();
            linkedName.remove(".png", Qt::CaseInsensitive);
            if (!linkedName.isEmpty() && linkedName != displayName) {
                downloadForGame(linkedName, gameId);
                return;
            }
        }

        // 3. 这个镜像不行，换下一个
        qDebug() << "cover mirror failed:" << gameId << url
                 << "err=" << (ok ? QStringLiteral("no-error") : errText)
                 << "bytes=" << data.size() << "head=" << data.left(20).toHex();
        startDownload(rest, gameId, displayName);
    });
}

void CoverManager::setCustomCover(const QString &sourceFilePath, const QString &gameId) {
    if (gameId.trimmed().isEmpty()) {
        qWarning() << "[CoverManager] Aborted: gameId is empty.";
        return;
    }

    QString cleanPath = QUrl(sourceFilePath).toLocalFile();
    QString targetPath = getLocalCachePath(gameId); // 结果应如 .../covers/NKJE.png [cite: 6]

    if (QFile::exists(targetPath)) QFile::remove(targetPath);

    if (QFile::copy(cleanPath, targetPath)) {
        qDebug() << "[Success] Custom cover for" << gameId << "saved to" << targetPath;
        // 触发信号，QML 端的 Connections 会收到并刷新
        emit coverDownloaded(gameId, "file://" + targetPath);
    }
}

QString CoverManager::getCoverPath(const RomInfo &info) {
    QString localFile = getLocalCachePath(info.fullGameId);

    // 如果本地已经有足够大的文件，说明已经是真图了
    if (QFile::exists(localFile) && QFile(localFile).size() > 1024) {
        return "file:///" + localFile;
    }

    // 否则，根据 RomMapper 提供的 GoodName 构造下载地址
    QString nameToUse = info.coverName.isEmpty()
            ? (info.goodName.isEmpty() ? info.internalName : info.goodName)
            : info.coverName;
    return buildGitHubUrl(nameToUse);
}
