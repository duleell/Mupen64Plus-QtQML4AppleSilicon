#include "rommodel.h"
#include "RomParser.h" // 引入解析服务
#include "RomMapper.h" // 引入解析服务
#include "CoverManager.h" // 引入解析服务


#include <QDirIterator>
#include <QDebug>

RomModel::RomModel(QObject *parent) : QAbstractListModel(parent)
{
    RomMapper::loadDatabase(":/qt/qml/Mupen64PlusQtQML/resources/No-Intro Nintendo - Nintendo 64.dat");


    // 修改 rommodel.cpp 构造函数里的 connect
    connect(CoverManager::instance(), &CoverManager::coverDownloaded,
            this, [this](const QString &gameId, const QString &localPath) {
                // 使用 QTimer::singleShot(0, ...) 确保在下一个事件循环刷新
                // 这样能保证 QML 已经彻底完成了 endResetModel 后的所有格子创建
                QTimer::singleShot(0, this, [this, gameId, localPath]() {
                    for (int i = 0; i < m_roms.size(); ++i) {
                        if (m_roms[i].fullGameId == gameId) {
                            m_roms[i].coverPath = localPath;
                            QModelIndex idx = index(i, 0);
                            emit dataChanged(idx, idx, {CoverPathRole});
                            break;
                        }
                    }
                });
            });
}

int RomModel::rowCount(const QModelIndex &parent) const
{
    Q_UNUSED(parent);
    return m_roms.size();
}

QVariant RomModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= m_roms.size())
        return QVariant();

    const RomInfo &info = m_roms.at(index.row());

    if (role == IsRunningRole) {
        if (m_activePath.isEmpty()) return false;

        // 严谨比对：确保两边都是绝对路径字符串
        QString currentAbs = QFileInfo(m_roms[index.row()].path).absoluteFilePath();

        // 如果你怀疑还是不对，可以在这里加一行打印（只打印匹配成功的情况）
        bool matches = (currentAbs == m_activePath);
        if (matches) {
            qDebug() << "Match Found at row:" << index.row();
        }
        return matches;
    }

    if (role == FullGameIdRole) return info.fullGameId;

    switch (role) {
    case NameRole:      return info.internalName;
    case PathRole:      return info.path;
    case CoverPathRole: return info.coverPath;
    case GoodNameRole:  qDebug() << "Sorting item:" << info.goodName;  return info.goodName;
    case GameIdRole:    return info.fullGameId;
    case RegionRole:    return info.regionName;
    case VersionRole:   return info.version;
    case PlayTimeRole:  return formatPlayTime(info.playTime);
    case SaveSlotRole:  return info.saveSlotPath;
    case CrcStringRole: return info.crcString;
    case EnglishNameRole: return info.englishName;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> RomModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles[NameRole]      = "name";
    roles[PathRole]      = "path";
    roles[CoverPathRole] = "coverPath";
    roles[FullGameIdRole] = "fullGameId";
    roles[GoodNameRole]  = "goodName";
    roles[GameIdRole]    = "gameId";
    roles[RegionRole]    = "region";
    roles[VersionRole]   = "version";
    roles[PlayTimeRole]  = "playTime";
    roles[SaveSlotRole]  = "saveSlot";
    roles[CrcStringRole] = "crc";
    roles[IsRunningRole] = "isRunning"; // 确保这个字符串和 QML 里用的一致
    roles[EnglishNameRole] = "englishName";
    return roles;
}

void RomModel::scanDirectory(const QString &dirPath) {
    if (dirPath.isEmpty()) return;

    beginResetModel();
    m_roms.clear();

    QStringList filters = {"*.z64", "*.n64", "*.v64"};
    QDirIterator it(dirPath, filters, QDir::Files, QDirIterator::Subdirectories);

    while (it.hasNext()) {
        m_roms.append(RomParser::parse(it.next()));
    }

    endResetModel(); // 必须先 end，让界面构建好每一行

    for (const auto &info : m_roms) {
        QString local = CoverManager::getLocalCachePath(info.fullGameId);
        if (!QFile::exists(local) || QFile(local).size() <= 1024) {
            // 统一用英文名去封面库找：官方 ROM 是 DAT 名，汉化 ROM 是 gameCode 反查到的英文名
            const QString lookupName = info.coverName.isEmpty() ? info.goodName : info.coverName;
            CoverManager::instance()->downloadForGame(lookupName, info.fullGameId);
        }
    }
    emit countChanged();
}

void RomModel::clear()
{
    beginResetModel();
    m_roms.clear();
    endResetModel();
    emit countChanged();
}

QString RomModel::formatPlayTime(int seconds) const
{
    if (seconds <= 0) return QStringLiteral("从未游玩");

    int hours = seconds / 3600;
    int minutes = (seconds % 3600) / 60;

    if (hours > 0) {
        return QString("%1小时 %2分钟").arg(hours).arg(minutes);
    }
    return QString("%1分钟").arg(minutes);
}

QString RomModel::activePath() const
{
    return m_activePath;
}

void RomModel::setActivePath(const QString &newActivePath)
{
    if (newActivePath.isEmpty()) {
        m_activePath = "";
        emit dataChanged(index(0, 0), index(m_roms.size() - 1, 0), {IsRunningRole});
        emit activePathChanged();
        return;
    }

    // 关键：强制转为标准绝对路径
    QString cleanPath = QFileInfo(newActivePath).absoluteFilePath();

    if (m_activePath == cleanPath) return;

    QString oldPath = m_activePath;
    m_activePath = cleanPath;

    // 刷新逻辑：遍历模型，比对规范化后的路径
    for (int i = 0; i < m_roms.size(); ++i) {
        QString itemAbsPath = QFileInfo(m_roms[i].path).absoluteFilePath();
        if (itemAbsPath == oldPath || itemAbsPath == m_activePath) {
            QModelIndex idx = index(i, 0);
            emit dataChanged(idx, idx, {IsRunningRole});
        }
    }

    qDebug() << "Active path set to:" << m_activePath;
    emit activePathChanged();
}
