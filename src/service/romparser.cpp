#include "RomParser.h"
#include "RomMapper.h"
#include "CoverManager.h"
#include <zlib.h>
#include <QFile>
#include <QtEndian>
#include <QFileInfo>
#include <QDebug>
#include <QStringConverter>
#include <QTextCodec>   // Qt6::Core5Compat，用于 GBK/GB18030 解码

// ---------------------------------------------------------------------------
// 解码 N64 ROM 头 0x20 处 20 字节的游戏名。
//
// 官方 ROM 这里基本是 ASCII；但汉化 ROM 会把 GBK(GB2312/GBK/GB18030) 的中文
// 直接塞进这 20 个字节（例如 "F-Zero X " + CE B4 C0 B4 C8 FC B3 B5 = 未来赛车）。
//
// 注意：Qt 6 的 QStringDecoder 只内置 UTF-8/16/32、Latin-1、System 这几种编码，
// QStringDecoder("GBK") / ("GB18030") 的 isValid() 恒为 false，
// 所以旧代码一定会掉进 QString::fromLatin1() 分支，
// 屏幕上就会出现 "F-Zero X Î´À´Èü³µ" 这种乱码。
// 这里改用 QTextCodec（Qt6::Core5Compat 模块）来真正解码 GB18030/Big5/Shift_JIS。
// ---------------------------------------------------------------------------
static bool containsCjk(const QString &s)
{
    for (const QChar &c : s) {
        const ushort u = c.unicode();
        if (u >= 0x3400 && u <= 0x9FFF)   // CJK 统一表意文字
            return true;
    }
    return false;
}

// 有些汉化 ROM 头部名是纯英文（如 "ZELDA MAJORA'S MASK"），但文件名以中文开头
// （"塞尔达传说 魔力面具[...]"）。取文件名的中文前缀作为显示名，就能中英文都显示。
static QString cjkPrefixOfFileName(const QString &filePath)
{
    const QString base = QFileInfo(filePath).completeBaseName();
    QString prefix;
    for (const QChar &c : base) {
        const ushort u = c.unicode();
        if (u >= 0x3400 && u <= 0x9FFF) {
            prefix.append(c);
        } else if (c == ' ' || c == '-' || c == '_') {
            if (prefix.isEmpty()) return QString();
            prefix.append(c);
        } else {
            break;
        }
    }
    return prefix.trimmed();
}

static QString decodeRomName(QByteArray raw)
{
    // 1) 去掉尾部 0x00 / 空格，并清掉中间可能夹带的 NUL
    int end = raw.size();
    while (end > 0 && (raw.at(end - 1) == '\0' || raw.at(end - 1) == ' '))
        --end;
    raw.truncate(end);
    raw.replace('\0', "");

    if (raw.isEmpty())
        return QString();

    // 2) 纯 ASCII（绝大多数官方 ROM）直接返回
    int highBytes = 0;
    for (char ch : raw) {
        if (static_cast<uchar>(ch) > 0x7F)
            ++highBytes;
    }
    if (highBytes == 0)
        return QString::fromLatin1(raw);

    // 3) 合法 UTF-8 优先（少数 ROM 用 UTF-8 存重音字符）
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    const QString asUtf8 = utf8(raw);
    if (!utf8.hasError() && !asUtf8.isEmpty() && !asUtf8.contains(QChar(0xFFFD)))
        return asUtf8;

    // 4) 高位字节占比很低时，多半是西欧字符（é/ü 之类），按 Latin-1 处理，
    //    避免把 "Pokemon" 里的 0xE9 误当成 GBK 双字节。
    if (highBytes * 4 < raw.size())          // < 25%
        return QString::fromLatin1(raw);

    // 5) 依次尝试汉化 ROM 常见的双字节编码，取第一个“无非法字节”的结果
    static const char *const candidates[] = { "GB18030", "Big5", "Shift_JIS", "EUC-KR" };
    for (const char *name : candidates) {
        QTextCodec *codec = QTextCodec::codecForName(name);
        if (!codec)
            continue;

        QTextCodec::ConverterState state;
        const QString text = codec->toUnicode(raw.constData(), raw.size(), &state);
        if (state.invalidChars == 0 && state.remainingChars == 0
            && !text.isEmpty() && !text.contains(QChar(0xFFFD))) {
            return text.trimmed();
        }
    }

    // 6) 兜底：1:1 映射，至少不丢字节
    return QString::fromLatin1(raw);
}

RomInfo RomParser::parse(const QString &filePath) {
    RomInfo info;
    info.path = filePath;

    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        info.goodName = QFileInfo(filePath).completeBaseName();
        return info;
    }

    // 读取 N64 ROM Header（前64个字节）
    QByteArray header = file.read(64);
    file.close();

    qDebug() << "ROM:" << info.path << " Header:" << header;

    if (header.size() < 64) {
        info.goodName = QFileInfo(filePath).completeBaseName();
        return info;
    }

    // --- 1. 处理字节序 ---
    uchar firstByte = static_cast<uchar>(header[0]);
    if (firstByte == 0x37) { // .v64
        for (int i = 0; i < 64; i += 2) std::swap(header[i], header[i+1]);
    } else if (firstByte == 0x40) { // .n64
        for (int i = 0; i < 64; i += 4) {
            char t0 = header[i], t1 = header[i+1], t2 = header[i+2], t3 = header[i+3];
            header[i] = t3; header[i+1] = t2; header[i+2] = t1; header[i+3] = t0;
        }
    }

    // --- 2. 提取 ID ---
    // 统一从 header 中截取，并去除可能存在的空字节或空格
    QByteArray nameBytes = header.mid(0x20, 20);    // internalName - 原始内部名称 (20字节)
    QString tempName = decodeRomName(nameBytes);    // ASCII / UTF-8 / GBK(Big5, Shift-JIS) 自动识别
    if (tempName.isEmpty())
        tempName = QFileInfo(filePath).completeBaseName();   // 名字为空时退回文件名

    info.internalName = tempName;

    QString mId = QString::fromLatin1(header.mid(0x3B, 1)).trimmed();           // manufacturerId - 制造商ID (通常是 'N')
    info.gameCode = QString::fromLatin1(header.mid(0x3C, 2)).trimmed();         // gameCode - 游戏代码 (如 "ZS")
    QString rId = QString::fromLatin1(header.mid(0x3E, 1)).trimmed();           // regionCode - 地区代码 ('E', 'J', 'P' 等)

    // 拼接fullGameId(如 NZSE：Legend of Zelda, The - Majora's Mask)
    info.fullGameId = mId + info.gameCode + rId;

    qDebug() << "fullGameID（serial） for Lookup:" << info.fullGameId;

    // 调用 zlib 计算全量 CRC32
    uint32_t crcValue = calculateN64CRC32(info.path);

    // 格式化为 8 位大写十六进制字符串 (对应 DAT 里的格式)
    // 例如：0xB428D8A7 -> "B428D8A7"
    QString crcHex = QString("%1").arg(crcValue, 8, 16, QChar('0')).toUpper();

    qDebug() << " crcHex（crc）:" << crcHex;

    // 其他信息
    info.manufacturerId = header.at(0x3B);
    info.regionCode = rId.isEmpty() ? '\0' : rId.at(0).toLatin1();   // 之前这里一直没赋值
    info.regionName = resolveRegion(info.regionCode);
    info.crc1 = qFromBigEndian<uint32_t>(header.mid(0x10, 4).data());
    info.crc2 = qFromBigEndian<uint32_t>(header.mid(0x14, 4).data());
    info.crcString = QString("%1-%2").arg(QString::number(info.crc1, 16).toUpper(), 8, '0')
                         .arg(QString::number(info.crc2, 16).toUpper(), 8, '0');

    // --- 3. 映射名称 ---
    // 调用 getName() 读取数据库中的 name (通过 serial，crc)
    QString standardName = RomMapper::getName(info.fullGameId, crcHex);

    if (!standardName.isEmpty()) {
        info.goodName = standardName;
    } else {
        // 数据库里实在没有，就用 ROM 内部的字节名（汉化 ROM 这里是中文，用于界面显示）
        info.goodName = toTitleCase(info.internalName);
    }

    // 查封面用的名字：能精确命中 DAT 就用它；汉化 ROM 用游戏代码反查官方英文名（FZ -> "F-Zero X (USA)"）
    info.coverName = standardName.isEmpty()
            ? RomMapper::findNameByGameCode(info.gameCode, QString(info.regionCode))
            : standardName;
    if (info.coverName.isEmpty())
        info.coverName = info.goodName;

    // 头部名是纯英文、文件名却以中文开头的汉化 ROM，用文件名里的中文前缀当显示名
    if (!containsCjk(info.goodName)) {
        const QString cn = cjkPrefixOfFileName(filePath);
        if (cn.size() >= 2)
            info.goodName = cn;
    }

    // 卡片上点一下可以在这两者之间切换：中文名 <-> 英文名
    if (containsCjk(info.goodName)) {
        const QString en = RomMapper::shortEnglishName(info.coverName, info.gameCode);
        if (!en.isEmpty())
            info.englishName = en;
    }

    qDebug() << " coverName(查封面用):" << info.coverName;

    qDebug() << " info.goodName:" << info.goodName;


    // --- 4. 获取封面路径 (只获取，不在这里下载) ---
    QString localFile = CoverManager::getLocalCachePath(info.fullGameId);

    // 只有本地存在真图（>1KB）时，才给 UI 路径
    if (QFile::exists(localFile) && QFile(localFile).size() > 1024) {
        info.coverPath = "file:///" + localFile;
    } else {
        // 本地没图，给一个默认占位图（或者留空）
        info.coverPath = "";
    }

    return info;
}

QString RomParser::resolveRegion(char code) {
    switch (code) {
    case 'A': return "Japan (Alt)";
    case 'B': return "Brazil";
    case 'C': return "China";
    case 'D': return "Germany";
    case 'E': return "USA";
    case 'F': return "France";
    case 'G': return "Gateway 64 (NTSC)";
    case 'H': return "Netherlands";
    case 'I': return "Italy";
    case 'J': return "Japan";
    case 'K': return "Korea";
    case 'L': return "Gateway 64 (PAL)";
    case 'N': return "Canada";
    case 'P': return "Europe";
    case 'S': return "Spain";
    case 'U': return "Australia";
    case 'W': return "Scandinavia";
    case 'X': return "Europe";
    case 'Y': return "Europe";
    default:  return "Unknown";
    }
}

QString RomParser::toTitleCase(const QString &str) {
    if (str.isEmpty()) return str;

    // 关键修复：检测是否包含中文 (Unicode 范围 > 127)
    for (const QChar &ch : str) {
        if (ch.unicode() > 127) {
            return str; // 如果是中文，直接返回原样，不准转小写！
        }
    }

    // 只有纯英文/ASCII 才执行以下逻辑
    QStringList words = str.toLower().split(' ', Qt::SkipEmptyParts);
    for (QString &word : words) {
        if (!word.isEmpty()) word[0] = word[0].toUpper();
    }
    return words.join(" ");
}

uint32_t RomParser::calculateN64CRC32(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) return 0;

    // 既然你有 M4 和 16GB 内存，直接 readAll 是最稳妥的
    QByteArray data = file.readAll();
    file.close();

    // 直接调用 zlib 的 crc32 函数
    // crc32(初始值, 数据指针, 数据长度)
    uLong crc = crc32(0L, Z_NULL, 0);
    crc = crc32(crc, reinterpret_cast<const Bytef*>(data.constData()), data.size());

    return static_cast<uint32_t>(crc);
}
