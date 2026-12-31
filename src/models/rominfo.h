#ifndef ROMINFO_H
#define ROMINFO_H

#include <QString>
#include <cstdint>

struct RomInfo {
    // --- 1. 静态身份信息 (完全对照 Header) ---
    QString path;           // 文件路径
    QString internalName;   // 0x20-0x32: 原始内部名称 (20字符)
    char manufacturerId;    // 0x3B: 制造商ID (通常是 'N')
    QString gameCode;       // 0x3C-0x3D: 游戏代码 (如 "SM")
    char regionCode;        // 0x3E: 地区代码 ('E', 'J', 'P' 等)
    uint8_t version;        // 0x3F: 版本号

    uint32_t crc1;          // 0x10-0x13
    uint32_t crc2;          // 0x14-0x17
    uint32_t clockRate;     // 0x04 (可选，极少数特殊游戏需要)
    uint32_t entryPoint;    // 0x08 (入口点地址)

    // --- 2. 界面显示优化 (Parser 处理后的结果) ---
    QString goodName;       // 显示用名称（汉化 ROM 是中文）
    QString coverName;      // 查封面用的名字（汉化 ROM 用对应的英文名）
    QString englishName;    // 简洁英文名，中文名下面那行（F-Zero X / Super Smash Bros.）
    QString regionName;     // "USA", "Japan" 等全称
    QString fullGameId;     // 组合 ID (例如 "NSME")

    // --- 3. 动态数据 (UI/业务相关) ---
    QString coverPath;      // 封面图路径
    int playTime = 0;       // 累计游戏时长 (秒)
    QString lastPlayed;     // 上次游玩时间
    QString saveSlotPath;   // 存档/截图路径
    QString developer;      // 开发商 (如: Rare, Konami)
    QString publisher;      // 发行商 (如: Nintendo)
    QString releaseYear;    // 发行年份

    // --- 4. 这里的 MD5/CRC 字符串形式 ---
    // 虽然 QML 不显式显示，但后端逻辑可能需要字符串形式的 Key
    QString md5;
    QString crcString;      // 将 crc1 和 crc2 拼接成的 16 进制字符串
};

#endif
