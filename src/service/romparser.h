#ifndef ROMPARSER_H
#define ROMPARSER_H

#include <QString>
#include "rominfo.h"

class RomParser {
public:
    // 核心静态函数：输入路径，返回填充好的 RomInfo
    static RomInfo parse(const QString &filePath);

private:
    static QString resolveRegion(char code);
    static QString toTitleCase(const QString &str);
    static uint32_t calculateN64CRC32(const QString &filePath);};

#endif // ROMPARSER_H
