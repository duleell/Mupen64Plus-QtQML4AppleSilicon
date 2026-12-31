#ifndef ROMMAPPER_H
#define ROMMAPPER_H

// rommapper.h
#include <QMultiHash>
#include <QString>
#include <QStringList>

class RomMapper {
public:
    struct GameInfo {
        QString name;
        QString crc;
    };

    static void loadDatabase(const QString &datPath);
    static QString getName(const QString &gameId, const QString &fullCrc);
    // 汉化 ROM 用：按 2 位游戏代码反查官方英文名（FZ -> "F-Zero X (USA)"）
    static QString findNameByGameCode(const QString &gameCode, const QString &regionCode);
    // 把 DAT 名精简成适合显示的英文名：去掉 (USA)/(Japan)/(Rev 1)...，处理 "X, The - Y"
    static QString shortEnglishName(const QString &datName, const QString &gameCode);

    // 封面名候选：DAT 名 -> 去掉非地区括号组（语言/GameCube/Rev 等）-> 游戏代码反查的官方名
    // libretro 缩略图库里经常缺 "(En,Fr,De)" 或 "(GameCube)" 这种组合，逐个试
    static QStringList coverCandidates(const QString &datName, const QString &gameCode, const QString &regionCode);
    static QString getCoverFileName(const QString &standardName);

private:
    static QMultiHash<QString, GameInfo> m_database;
};

#endif
