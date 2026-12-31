#include "RomMapper.h"
#include <QFile>
#include <QTextStream>
#include <QRegularExpression>

QMultiHash<QString, RomMapper::GameInfo> RomMapper::m_database;

void RomMapper::loadDatabase(const QString &datPath) {
    QFile file(datPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning() << "Cannot open database file:" << datPath;
        return;
    }

    QTextStream in(&file);
    QString currentName;

    // 定义三个精准的正则表达式
    QRegularExpression nameRegex("name\\s+\"([^\"]+)\"");
    QRegularExpression crcRegex("crc\\s+([0-9A-Fa-f]{8})");
    QRegularExpression serialRegex("serial\\s+\"([^\"]+)\"");

    m_database.clear(); // 加载前清空，防止重复加载

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();

        // 1. 捕获游戏名
        // 逻辑：遇到以 name 开头的行，更新 currentName
        if (line.startsWith("name ")) {
            auto nMatch = nameRegex.match(line);
            if (nMatch.hasMatch()) {
                currentName = nMatch.captured(1);
            }
            continue;
        }

        // 2. 捕获 ROM 详情 (包含 CRC 和 Serial)
        if (line.startsWith("rom (")) {
            auto cMatch = crcRegex.match(line);
            auto sMatch = serialRegex.match(line);

            // 只有当 CRC 和 Serial 同时存在时才记录
            if (cMatch.hasMatch() && sMatch.hasMatch()) {
                QString crc = cMatch.captured(1).toUpper();
                QString serial = sMatch.captured(1).trimmed();

                GameInfo info = { currentName, crc };
                m_database.insert(serial, info);
            }
        }
    }

    qDebug() << "Database loaded." << m_database.size() << "entries stored.";
    file.close();
}


QString RomMapper::getName(const QString &gameId, const QString &fullCrc) {
    QList<GameInfo> candidates = m_database.values(gameId);

    qDebug() << "--- Lookup ID:" << gameId << "Expected CRC:" << fullCrc.toUpper();

    for (const auto &item : candidates) {
        // 关键打印：看看数据库里存的到底是什么
        qDebug() << "  Candidate Name:" << item.name << "DB_CRC:" << item.crc;

        if (item.crc == fullCrc.toUpper()) {
            qDebug() << "  [SUCCESS] Match found!";
            return item.name;
        }
    }

    qDebug() << "  [FAILURE] No CRC match, returning first candidate:" << (candidates.isEmpty() ? "NONE" : candidates.first().name);
    return candidates.isEmpty() ? "" : candidates.first().name;
}

// rommapper.cpp

// 汉化 ROM 的 serial（如 "BFZC"）在 No-Intro DAT 里查不到，但 2 位游戏代码（"FZ"）各版本通用。
// 用它反查一条官方条目，取英文名去 libretro 缩略图库找封面。
QString RomMapper::findNameByGameCode(const QString &gameCode, const QString &regionCode)
{
    if (gameCode.size() < 2)
        return QString();

    QString bestName;
    int bestScore = -100000;

    for (auto it = m_database.constBegin(); it != m_database.constEnd(); ++it) {
        const QString &serial = it.key();
        if (serial.size() < 4 || serial.mid(1, 2) != gameCode)
            continue;

        const QString name = it.value().name;
        const QChar region = serial.at(3);

        int score = 0;
        if (!regionCode.isEmpty() && region == regionCode.at(0)) score = 400;
        else if (region == 'E') score = 300;   // USA
        else if (region == 'P') score = 200;   // Europe
        else if (region == 'J') score = 100;   // Japan
        else                    score = 10;

        // 优先干净的名字：封面库里 "(Beta)"、"(Rev 1)"、"(GameCube)" 这类多半没有图
        if (name.contains("(Beta)") || name.contains("(Proto)") || name.contains("(Demo)")
            || name.contains("(GameCube)") || name.contains("(Virtual Console)"))
            score -= 50;
        if (name.contains("(Rev "))
            score -= 10;

        // 同分时取最短的名字（"F-Zero X (USA)" 优于 "F-Zero X (USA) (Rev 1)"）
        if (score > bestScore || (score == bestScore && name.size() < bestName.size())) {
            bestScore = score;
            bestName = name;
        }
    }

    return bestName;
}

// "Legend of Zelda, The - Majora's Mask (USA)" -> "The Legend of Zelda - Majora's Mask"
// "Wave Race 64 - Kawasaki Jet Ski (USA)"     -> "Wave Race 64 - Kawasaki Jet Ski"
QString RomMapper::shortEnglishName(const QString &datName, const QString &gameCode)
{
    // 少数 DAT 条目是罗马字/别名，手动给个英文名
    static const QHash<QString, QString> kOverrides = {
        { QStringLiteral("AF"), QStringLiteral("Animal Forest") },
        { QStringLiteral("GU"), QStringLiteral("Sin and Punishment") },
        { QStringLiteral("CX"), QStringLiteral("Custom Robo") },
    };
    if (kOverrides.contains(gameCode))
        return kOverrides.value(gameCode);

    QString name = datName.simplified();

    // 去掉尾部的 (USA) / (Japan) / (Rev 1) / (En,Ja) ...
    static const QRegularExpression trailingGroup(QStringLiteral(R"(\s*\([^()]*\)\s*$)"));
    for (QRegularExpressionMatch m = trailingGroup.match(name); m.hasMatch(); m = trailingGroup.match(name))
        name = name.left(m.capturedStart()).trimmed();

    // "Zelda, The - X" -> "The Zelda - X"
    static const QRegularExpression theSuffix(QStringLiteral(R"(^(.+?), The(\s*-\s*.*)?$)"));
    const QRegularExpressionMatch m = theSuffix.match(name);
    if (m.hasMatch())
        name = QStringLiteral("The ") + m.captured(1) + m.captured(2);

    return name.trimmed();
}

QStringList RomMapper::coverCandidates(const QString &datName, const QString &gameCode,
                                       const QString &regionCode)
{
    QStringList out;
    if (datName.isEmpty()) return out;
    out << datName;

    // 括号组：地区 / 语言 / 平台 / 版本
    static const QStringList regionNames = {
        "USA", "Europe", "Japan", "World", "Australia", "Canada", "Brazil",
        "Germany", "France", "China", "Korea", "Spain", "Italy", "Netherlands",
        "Scandinavia", "Asia", "Japan, Asia", "Europe, Australia"
    };
    static const QRegularExpression groupRe(QStringLiteral(R"(\(([^()]*)\))"));

    struct Group { int start; int len; QString inner; };
    QList<Group> groups;
    for (QRegularExpressionMatchIterator it = groupRe.globalMatch(datName); it.hasNext();) {
        const QRegularExpressionMatch m = it.next();
        groups << Group{static_cast<int>(m.capturedStart()), static_cast<int>(m.capturedLength()),
                        m.captured(1).trimmed()};
    }

    // 可以去掉的“非地区”组（语言、GameCube、Rev 1、Beta、Proto 等）
    QList<Group> optional;
    for (const Group &g : groups)
        if (!regionNames.contains(g.inner)) optional << g;

    // 1) 按“去掉的组数”从少到多枚举所有组合：
    //    Master Quest (Europe) (En,Fr,De) (GameCube)
    //      -> ... (Europe) (GameCube)      （只去掉语言，图库里就是这个名字）
    //    Majora's Mask (USA) (GameCube)
    //      -> ... (USA)                    （只去掉 GameCube）
    const int n = optional.size();
    const int limit = qMin(n, 6);                     // 最多 2^6 种组合，防止跑飞
    QList<QStringList> byCount(limit + 1);
    for (int mask = 1; mask < (1 << limit); ++mask) {
        int bits = 0;
        QString name = datName;
        for (int i = limit - 1; i >= 0; --i) {        // 从后往前删，位置才不乱
            if (mask & (1 << i)) {
                name.remove(optional.at(i).start, optional.at(i).len);
                ++bits;
            }
        }
        name = name.simplified();
        if (!name.isEmpty() && !byCount.at(bits).contains(name))
            byCount[bits] << name;
    }
    for (int bits = 1; bits <= limit; ++bits)
        for (const QString &name : byCount.at(bits))
            if (!out.contains(name)) out << name;

    // 2) 同名不同地区：把地区括号互换后再试
    static const QRegularExpression regionRe(
            QStringLiteral(R"(\((USA|Europe|Japan|World|Australia|Germany|France|Spain|Italy|Netherlands|Korea|China|Brazil|Canada|Scandinavia)\))"));
    static const QStringList regionOptions = {"(USA)", "(Europe)", "(Japan)", "(World)", "(Australia)"};
    const QStringList bases = out;
    for (const QString &base : bases) {
        const QRegularExpressionMatch m = regionRe.match(base);
        if (!m.hasMatch()) continue;
        for (const QString &r : regionOptions) {
            const QString variant = (base.left(m.capturedStart()) + r + base.mid(m.capturedEnd())).simplified();
            if (!variant.isEmpty() && !out.contains(variant))
                out << variant;
        }
    }

    // 3) 最后才退到“游戏代码反查的官方名”
    const QString byCode = findNameByGameCode(gameCode, regionCode);
    if (!byCode.isEmpty() && !out.contains(byCode))
        out << byCode;

    return out;
}

QString RomMapper::getCoverFileName(const QString &standardName) {
    // 针对这类特殊的 Proto 游戏做硬匹配映射
    // 这样既不破坏主逻辑，又能解决个别特例
    static const QHash<QString, QString> specialCovers = {
        {"Dinosaur Planet (USA) (Proto)", "Dinosaur Planet (USA) (Proto) (2000-12-01)"}
    };

    QString fileName = specialCovers.value(standardName, standardName);

    // 返回拼接后的完整文件名
    return fileName + ".png";
}
