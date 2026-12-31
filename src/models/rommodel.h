#ifndef ROMMODEL_H
#define ROMMODEL_H

#include <QAbstractListModel>
#include <QtQml>
#include "rominfo.h" // 引用独立的数据结构

class RomModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(QString activePath READ activePath WRITE setActivePath NOTIFY activePathChanged)

public:
    explicit RomModel(QObject *parent = nullptr);

    // 定义 QML 角色，与 RomInfo 中的字段对应
    enum RomRoles {
        NameRole = Qt::UserRole + 1,
        PathRole,
        CoverPathRole,
        FullGameIdRole,
        GoodNameRole,
        GameIdRole,     // 新增：NSME 格式 ID
        RegionRole,     // 新增：地区全称
        VersionRole,    // 新增：版本号
        PlayTimeRole,   // 新增：游玩时长
        SaveSlotRole,   // 新增：存档信息
        CrcStringRole,   // 新增：CRC1-CRC2 字符串
        IsRunningRole = Qt::UserRole + 11,  // 新增：是否正在运行
        EnglishNameRole = Qt::UserRole + 12 // 新增：简洁英文名
    };
    Q_ENUM(RomRoles)

    // QAbstractListModel 必须实现的接口
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    // QML 调用的方法
    Q_INVOKABLE void scanDirectory(const QString &dirPath);
    Q_INVOKABLE void clear();

    QString activePath() const;
    void setActivePath(const QString &newActivePath);

signals:
    void countChanged();

    void activePathChanged();

private:
    QList<RomInfo> m_roms;

    // 内部辅助：格式化时长显示
    QString formatPlayTime(int seconds) const;
    QString m_activePath;
};

#endif // ROMMODEL_H
