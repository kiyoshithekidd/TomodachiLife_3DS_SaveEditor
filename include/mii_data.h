#pragma once

#include "save_io.h"
#include "item_mapping.h"
#include <vector>
#include <stdio.h>

static const int MAX_MIIS = 100;

static inline u32 getMiiStride(SaveRegion reg) {
    return (reg == REGION_JP) ? 0x590 : 0x660;
}

static inline u64 getMiiFieldOffset(SaveRegion reg, int slot, u64 usBase, u64 jpBase) {
    u64 base = (reg == REGION_JP) ? jpBase : usBase;
    return base + ((u64)slot * (u64)getMiiStride(reg));
}

struct MiiEntry {
    int slotIndex;
    bool isRegistered;
    // Profile
    char nickname[32];
    char firstName[48];
    char lastName[48];
    u8 gender;          // 0 = Male, 1 = Female (0x1C88 bit 0)
    u8 birthMonth;      // 0 = Unset, 1..12 (0x1C88 bits 4..1)
    u8 birthDay;        // 0 = Unset, 1..31 (0x1C88 bits 7..5 | 0x1C89 bits 1..0)
    u8 favColor;        // 0..11 (0x1C89 bits 5..2)
    u8 relationToYou;   // 0..11
    u8 grownUpFlag;     // 0 or 1 = Adult (can marry), 2 = Kid
    char catchphrase[48]; // 0x1D20 US/EU/KR, 0x1CF0 JP (16 UTF-16 chars)
    bool catchphraseDirty; // only write 0x1D20 when explicitly edited (#63)
    u8 sharing;         // 0/1 (0x1CA0 bit 0 US/EU/KR, 0x1C70 bit 0 JP)
    u8 copying;         // 0/1 (0x1C71 bit 0 US/EU/KR, 0x1C41 bit 0 JP)
    // Status
    u8 level;           // 1..99
    u8 experience;      // 0..99
    u32 pampered;       // 0..99999999
    u32 pocketMoney;    // 0..99999999
    u32 splurge;        // 0..99999999
    u8 hairColor;       // 1 = Natural, 128..191 = Spray
    u8 stomach;         // 0..100
    u8 apartmentRoom;   // 0..99
    u8 miiHome;         // 0..49 or 0xFF
    // Equipped & Gifts
    u16 equippedClothes;      // 0x1D42 US/EU/KR, 0x1D12 JP (raw MSBT Clothes ID)
    u8  equippedClothesColor; // 0..7 from 0x1D11..0x1D12 bits 6..8 (JP 0x1CE1..0x1CE2)
    u16 equippedHat;          // 0x1D44 US/EU/KR, 0x1D14 JP (raw MSBT Hat ID, or 0xFFFF = None)
    u8  equippedHatColor;     // 0..7 from 0x1D12 bits 2..4 (JP 0x1CE2)
    u16 equippedInterior;     // 0x1F20 US/EU/KR, 0x1E20 JP (raw MSBT Room ID)
    bool equippedClothesDirty;
    bool equippedHatDirty;
    bool equippedInteriorDirty;
    u16 levelUpGifts[8];      // 0x2258..0x2266 US/EU/KR, 0x2158..0x2166 JP (0..27 or 0xFFFF)
    bool levelUpGiftsDirty;
    // Voice & Personality
    u8 voice[6];        // 0..100
    u8 personality[5];  // 1..8
    // Food Likes / Dislikes (0x2298..0x22A4 US/EU/KR, 0x2198..0x21A4 JP; raw internal Food IDs)
    u16 superFavFood;   // 0x2298 (foodsDirtyMask bit 0)
    u16 worstEverFood;  // 0x229A (foodsDirtyMask bit 6)
    u16 allTimeFavFood; // 0x229C (foodsDirtyMask bit 1)
    u16 worstFood;      // 0x229E (foodsDirtyMask bit 5)
    u16 favFood1;       // 0x22A0 (foodsDirtyMask bit 2)
    u16 favFood2;       // 0x22A2 (foodsDirtyMask bit 3)
    u16 favFood3;       // 0x22A4 (foodsDirtyMask bit 4)
    u8  foodsDirtyMask; // bit (fieldIdx - 3) set when edited
    u8  eatenFoods[32]; // 0x1F30..0x1F4F US/EU/KR, 0x1E30..0x1E4F JP (eaten/discovered bitmask)
};

static inline bool isMiiFoodEaten(const MiiEntry& m, SaveRegion reg, u16 msbtId) {
    if (msbtId == 0xFFFF) return true;
    if (reg != REGION_US && reg != REGION_EU) return true;
    int packed = foodMsbtToPackedSlot(reg, msbtId);
    if (packed < 0 || packed >= 256) return true;
    return (m.eatenFoods[packed / 8] & (u8)(1u << (packed % 8))) != 0;
}

static inline const char* getFavColorName(u8 c) {
    static const char* NAMES[12] = {
        "Red", "Orange", "Yellow", "Lime", "Green", "Blue",
        "Cyan", "Pink", "Purple", "Brown", "White", "Black"
    };
    return (c < 12) ? NAMES[c] : "Unknown";
}

static inline const char* getMonthName(u8 m) {
    static const char* NAMES[13] = {
        "Unset", "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"
    };
    return (m <= 12) ? NAMES[m] : "Unset";
}

static inline const char* getRelationName(u8 r) {
    static const char* NAMES[12] = {
        "None", "Spouse", "Parent", "Child", "Sibling", "Friend",
        "Relative", "Self", "Other", "Grandparent", "Grandchild", "Cousin"
    };
    return (r < 12) ? NAMES[r] : "Other";
}

static inline const char* getLevelUpGiftName(u16 id) {
    if (id == 0xFFFF) return "None";
    static const char* GIFTS[28] = {
        "Cell Phone", "Nintendo 3DS XL", "Study Kit", "Laptop",
        "CD", "Book", "Wii U", "Yoga Manual",
        "Treadmill", "Mirror", "Guitar", "Maracas",
        "Rent-a-Cat Coupon", "Beauty Kit", "Scale", "Ballet Manual",
        "Hula-Dancing Manual", "Soccer Ball", "Fishing Pole", "Baseball Bat",
        "Bubble Blower", "Tennis Racket", "Golf Club", "Punching Bag",
        "Rent-a-Dog Coupon", "Skateboard", "Kite", "Metal Detector"
    };
    return (id < 28) ? GIFTS[id] : "Gift";
}

static inline void readMiiEntry(SafeFile* file, SaveRegion reg, int slot, MiiEntry& m) {
    memset(&m, 0, sizeof(m));
    m.slotIndex = slot;
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return;

    u32 br = 0;
    u8 regFlag = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x22C8, 0x21C8), &regFlag, 1, &br);
    m.isRegistered = (regFlag == 1);

    u16 nick16[11] = {0};
    u16 first16[16] = {0};
    u16 last16[16] = {0};
    file->read(getMiiFieldOffset(reg, slot, 0x1C8A, 0x1C5A), nick16, 20, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1CD0, 0x1CA0), first16, 30, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1CF0, 0x1CC0), last16, 30, &br);
    utf16le_to_utf8_buf(m.nickname, sizeof(m.nickname), nick16, 10);
    utf16le_to_utf8_buf(m.firstName, sizeof(m.firstName), first16, 15);
    utf16le_to_utf8_buf(m.lastName, sizeof(m.lastName), last16, 15);
    if (m.nickname[0] == '\0') snprintf(m.nickname, sizeof(m.nickname), "Mii #%d", slot + 1);

    // CFSD bitfields at 0x1C88 & 0x1C89 (US/EU/KR) / 0x1C58 & 0x1C59 (JP)
    u8 b88 = 0, b89 = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x1C88, 0x1C58), &b88, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1C89, 0x1C59), &b89, 1, &br);
    m.gender     = b88 & 0x01;
    m.birthMonth = (b88 >> 1) & 0x0F;
    m.birthDay   = ((b88 >> 5) & 0x07) | ((b89 & 0x03) << 3);
    m.favColor   = (b89 >> 2) & 0x0F;

    file->read(getMiiFieldOffset(reg, slot, 0x1F2D, 0x1E2D), &m.relationToYou, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x22AE, 0x21AE), &m.grownUpFlag, 1, &br);

    u8 rawSharing = 0, rawCopying = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x1CA0, 0x1C70), &rawSharing, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1C71, 0x1C41), &rawCopying, 1, &br);
    m.sharing = rawSharing & 0x01;
    m.copying = rawCopying & 0x01;

    u16 catch16[17] = {0};
    file->read(getMiiFieldOffset(reg, slot, 0x1D20, 0x1CF0), catch16, 32, &br);
    utf16le_to_utf8_buf(m.catchphrase, sizeof(m.catchphrase), catch16, 16);
    m.catchphraseDirty = false;

    file->read(getMiiFieldOffset(reg, slot, 0x1F22, 0x1E22), &m.experience, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1F23, 0x1E23), &m.level, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1F24, 0x1E24), &m.pampered, 4, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1F28, 0x1E28), &m.pocketMoney, 4, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x22B0, 0x21B0), &m.splurge, 4, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1D13, 0x1CE3), &m.hairColor, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x2293, 0x2193), &m.stomach, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x22A8, 0x21A8), &m.apartmentRoom, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x22A9, 0x21A9), &m.miiHome, 1, &br);

    u8 b11 = 0, b12 = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x1D11, 0x1CE1), &b11, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1D12, 0x1CE2), &b12, 1, &br);
    m.equippedClothesColor = (u8)(((b11 >> 6) & 0x03) | ((b12 & 0x01) << 2));
    m.equippedHatColor     = (u8)((b12 >> 2) & 0x07);

    file->read(getMiiFieldOffset(reg, slot, 0x1D42, 0x1D12), &m.equippedClothes, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1D44, 0x1D14), &m.equippedHat, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1F20, 0x1E20), &m.equippedInterior, 2, &br);
    m.equippedClothesDirty  = false;
    m.equippedHatDirty      = false;
    m.equippedInteriorDirty = false;
    for (int g = 0; g < 8; g++) {
        file->read(getMiiFieldOffset(reg, slot, 0x2258 + g * 2, 0x2158 + g * 2), &m.levelUpGifts[g], 2, &br);
    }
    m.levelUpGiftsDirty = false;

    file->read(getMiiFieldOffset(reg, slot, 0x1D7A, 0x1D4A), m.voice, 6, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1D80, 0x1D50), m.personality, 5, &br);

    file->read(getMiiFieldOffset(reg, slot, 0x2298, 0x2198), &m.superFavFood, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x229A, 0x219A), &m.worstEverFood, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x229C, 0x219C), &m.allTimeFavFood, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x229E, 0x219E), &m.worstFood, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x22A0, 0x21A0), &m.favFood1, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x22A2, 0x21A2), &m.favFood2, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x22A4, 0x21A4), &m.favFood3, 2, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1F30, 0x1E30), m.eatenFoods, 32, &br);
    m.foodsDirtyMask = 0;
}

static inline void scanRegisteredMiis(SafeFile* file, SaveRegion reg, std::vector<MiiEntry>& outList) {
    outList.clear();
    if (!file || !file->isOpen()) return;
    for (int i = 0; i < MAX_MIIS; i++) {
        u8 regFlag = 0;
        u32 br = 0;
        file->read(getMiiFieldOffset(reg, i, 0x22C8, 0x21C8), &regFlag, 1, &br);
        if (regFlag == 1) {
            MiiEntry entry;
            readMiiEntry(file, reg, i, entry);
            outList.push_back(entry);
        }
    }
}

static inline u64 getMiiTableBase(SaveRegion reg) {
    return (reg == REGION_JP) ? 0x1C40 : 0x1C70;
}

static inline u16 computeCfsdCrc16Xmodem(const u8* data, size_t len) {
    u16 crc = 0x0000;
    for (size_t idx = 0; idx < len; idx++) {
        u8 b = data[idx];
        for (int i = 0; i < 8; i++) {
            bool bit = ((b >> (7 - i)) & 1) != 0;
            bool c15 = ((crc >> 15) & 1) != 0;
            crc = (u16)(crc << 1);
            if (c15 ^ bit) crc ^= 0x1021;
        }
    }
    return crc;
}

static inline bool updateMiiCfsdChecksum(SafeFile* file, SaveRegion reg, int slot) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return false;
    u64 slotBase = getMiiTableBase(reg) + (u64)slot * (u64)getMiiStride(reg);
    u8 cfsd[0x5E] = {0};
    u32 br = 0;
    if (R_FAILED(file->read(slotBase, cfsd, 0x5E, &br)) || br != 0x5E) return false;
    u16 crc = computeCfsdCrc16Xmodem(cfsd, 0x5E);
    u8 stored[2] = {0, 0};
    file->read(slotBase + 0x5E, stored, 2, &br);
    u16 oldCrc = (u16)(((u16)stored[0] << 8) | (u16)stored[1]);
    if (oldCrc == crc) return false;
    u8 newCrc[2] = { (u8)((crc >> 8) & 0xFF), (u8)(crc & 0xFF) };
    u32 bw = 0;
    file->write(slotBase + 0x5E, newCrc, 2, &bw);
    return true;
}

static inline int verifyAndRepairAllMiiChecksums(SafeFile* file, SafeArchive* archive, SaveRegion reg, int* outChecked = nullptr) {
    if (!file || !file->isOpen()) return 0;
    int checked = 0, fixed = 0;
    for (int i = 0; i < MAX_MIIS; i++) {
        u8 regFlag = 0;
        u32 br = 0;
        file->read(getMiiFieldOffset(reg, i, 0x22C8, 0x21C8), &regFlag, 1, &br);
        if (regFlag == 1) {
            checked++;
            if (updateMiiCfsdChecksum(file, reg, i)) fixed++;
        }
    }
    if (outChecked) *outChecked = checked;
    if (fixed > 0 && archive && archive->get() != 0) archive->commit();
    return fixed;
}

static inline void writeMiiEntry(SafeFile* file, SafeArchive* archive, SaveRegion reg, const MiiEntry& in) {
    if (!file || !file->isOpen() || in.slotIndex < 0 || in.slotIndex >= MAX_MIIS) return;
    int slot = in.slotIndex;
    u32 bw = 0;

    u8 gender = (in.gender > 1) ? 1 : in.gender;
    u8 bMonth = (in.birthMonth > 12) ? 12 : in.birthMonth;
    u8 bDay   = (in.birthDay > 31) ? 31 : in.birthDay;
    u8 favCol = (in.favColor > 11) ? 11 : in.favColor;
    u8 relYou = (in.relationToYou > 11) ? 0 : in.relationToYou;
    u8 grown  = (in.grownUpFlag > 2) ? 0 : in.grownUpFlag;
    u8 xp     = (in.experience > 99) ? 99 : in.experience;
    u8 lv     = (in.level < 1) ? 1 : ((in.level > 99) ? 99 : in.level);
    u32 pamp  = (in.pampered > 99999999) ? 99999999 : in.pampered;
    u32 pock  = (in.pocketMoney > 99999999) ? 99999999 : in.pocketMoney;
    u32 splr  = (in.splurge > 99999999) ? 99999999 : in.splurge;
    u8 stom   = (in.stomach > 100) ? 100 : in.stomach;
    u8 room   = (in.apartmentRoom > 99) ? 99 : in.apartmentRoom;

    u16 nick16[10] = {0};
    u16 first16[15] = {0};
    u16 last16[15] = {0};
    utf8_to_utf16le_buf(nick16, 10, in.nickname);
    utf8_to_utf16le_buf(first16, 15, in.firstName);
    utf8_to_utf16le_buf(last16, 15, in.lastName);

    file->write(getMiiFieldOffset(reg, slot, 0x1C8A, 0x1C5A), nick16, 20, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1CD0, 0x1CA0), first16, 30, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1CF0, 0x1CC0), last16, 30, &bw);

    // Read-modify-write CFSD bitfields (preserving bits 7..6 of 0x1C89)
    u8 b88 = 0, b89 = 0;
    u32 br = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x1C88, 0x1C58), &b88, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1C89, 0x1C59), &b89, 1, &br);
    b88 = (u8)((gender & 0x01) | ((bMonth & 0x0F) << 1) | ((bDay & 0x07) << 5));
    b89 = (u8)((b89 & 0xC0) | ((bDay >> 3) & 0x03) | ((favCol & 0x0F) << 2));

    file->write(getMiiFieldOffset(reg, slot, 0x1C88, 0x1C58), &b88, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1C89, 0x1C59), &b89, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1F2D, 0x1E2D), &relYou, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x22AE, 0x21AE), &grown, 1, &bw);

    u8 rawSharing = 0, rawCopying = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x1CA0, 0x1C70), &rawSharing, 1, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1C71, 0x1C41), &rawCopying, 1, &br);
    rawSharing = (u8)((rawSharing & 0xFE) | (in.sharing & 0x01));
    rawCopying = (u8)((rawCopying & 0xFE) | (in.copying & 0x01));
    file->write(getMiiFieldOffset(reg, slot, 0x1CA0, 0x1C70), &rawSharing, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1C71, 0x1C41), &rawCopying, 1, &bw);

    if (in.catchphraseDirty) {
        u16 catch16[16] = {0};
        utf8_to_utf16le_buf(catch16, 16, in.catchphrase);
        file->write(getMiiFieldOffset(reg, slot, 0x1D20, 0x1CF0), catch16, 32, &bw);
    }

    file->write(getMiiFieldOffset(reg, slot, 0x1F22, 0x1E22), &xp, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1F23, 0x1E23), &lv, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1F24, 0x1E24), &pamp, 4, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1F28, 0x1E28), &pock, 4, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x22B0, 0x21B0), &splr, 4, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1D13, 0x1CE3), &in.hairColor, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x2293, 0x2193), &stom, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x22A8, 0x21A8), &room, 1, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x22A9, 0x21A9), &in.miiHome, 1, &bw);

    // Equipped Clothes, Hat, Interior + Color Bitfields + Personal Wardrobe Sync (#68, #70, #71)
    if (in.equippedClothesDirty || in.equippedHatDirty) {
        u8 b11 = 0, b12 = 0;
        file->read(getMiiFieldOffset(reg, slot, 0x1D11, 0x1CE1), &b11, 1, &br);
        file->read(getMiiFieldOffset(reg, slot, 0x1D12, 0x1CE2), &b12, 1, &br);

        if (in.equippedClothesDirty) {
            bool validC = (reg == REGION_US || reg == REGION_EU)
                              ? isValidClothesMsbtId(in.equippedClothes)
                              : (in.equippedClothes < 492);
            if (validC) {
                u8 cCol = in.equippedClothesColor & 0x07;
                b11 = (u8)((b11 & 0x3F) | ((cCol & 0x03) << 6));
                b12 = (u8)((b12 & 0xFE) | ((cCol >> 2) & 0x01));
                file->write(getMiiFieldOffset(reg, slot, 0x1D42, 0x1D12), &in.equippedClothes, 2, &bw);
                if (reg == REGION_US || reg == REGION_EU) {
                    int packedC = clothesMsbtToPackedSlot(in.equippedClothes);
                    if (packedC >= 0 && packedC < 504) {
                        u64 wOff = getMiiFieldOffset(reg, slot, 0x1F70 + (u64)packedC, 0x1E70 + (u64)packedC);
                        u8 wByte = 0;
                        file->read(wOff, &wByte, 1, &br);
                        wByte |= (u8)(1u << cCol);
                        file->write(wOff, &wByte, 1, &bw);
                    }
                }
            }
        }
        if (in.equippedHatDirty) {
            bool validH = (reg == REGION_US || reg == REGION_EU)
                              ? isValidHatMsbtId(in.equippedHat)
                              : (in.equippedHat == 0xFFFF || in.equippedHat < 267);
            if (validH) {
                u8 hCol = (in.equippedHat == 0xFFFF) ? 0 : (in.equippedHatColor & 0x07);
                b12 = (u8)((b12 & 0xE3) | ((hCol & 0x07) << 2));
                file->write(getMiiFieldOffset(reg, slot, 0x1D44, 0x1D14), &in.equippedHat, 2, &bw);
                if (in.equippedHat != 0xFFFF && (reg == REGION_US || reg == REGION_EU)) {
                    int packedH = hatMsbtToPackedSlot(in.equippedHat);
                    if (packedH >= 0 && packedH < 240) {
                        u64 wOff = getMiiFieldOffset(reg, slot, 0x2168 + (u64)packedH, 0x2068 + (u64)packedH);
                        u8 wByte = 0;
                        file->read(wOff, &wByte, 1, &br);
                        wByte |= (u8)(1u << hCol);
                        file->write(wOff, &wByte, 1, &bw);
                    }
                }
            }
        }
        file->write(getMiiFieldOffset(reg, slot, 0x1D11, 0x1CE1), &b11, 1, &bw);
        file->write(getMiiFieldOffset(reg, slot, 0x1D12, 0x1CE2), &b12, 1, &bw);
    }

    if (in.equippedInteriorDirty) {
        bool validI = (reg == REGION_US || reg == REGION_EU)
                          ? isValidInteriorMsbtId(in.equippedInterior)
                          : (in.equippedInterior < 112);
        if (validI) {
            file->write(getMiiFieldOffset(reg, slot, 0x1F20, 0x1E20), &in.equippedInterior, 2, &bw);
            if (in.equippedInterior >= 8 && (reg == REGION_US || reg == REGION_EU)) {
                int packedI = interiorMsbtToPackedSlot(in.equippedInterior);
                if (packedI >= 0 && packedI < 102) {
                    u64 iOff = getMiiFieldOffset(reg, slot, 0x1F59 + (u64)(packedI / 8), 0x1E59 + (u64)(packedI / 8));
                    u8 iByte = 0;
                    file->read(iOff, &iByte, 1, &br);
                    iByte |= (u8)(1u << (packedI % 8));
                    file->write(iOff, &iByte, 1, &bw);
                }
            }
        }
    }
    // Always reconcile Owned Level-Up Gifts bitmask (0x1F54..0x1F57) with levelUpGifts[0..7]
    {
        u32 giftMask = 0;
        file->read(getMiiFieldOffset(reg, slot, 0x1F54, 0x1E54), &giftMask, 4, &br);
        u32 newMask = giftMask & 0xF0000000u; // preserve bits 28..31; rebuild 0..27 from active Level-Up Gifts
        for (int g = 0; g < 8; g++) {
            u16 gid = in.levelUpGifts[g];
            if (gid != 0xFFFF && gid >= 28) gid = 0xFFFF;
            if (in.levelUpGiftsDirty) {
                file->write(getMiiFieldOffset(reg, slot, 0x2258 + g * 2, 0x2158 + g * 2), &gid, 2, &bw);
            }
            if (gid < 28) newMask |= (1u << gid);
        }
        if (in.levelUpGiftsDirty || newMask != giftMask) {
            file->write(getMiiFieldOffset(reg, slot, 0x1F54, 0x1E54), &newMask, 4, &bw);
        }
    }

    u8 voiceClamped[6];
    for (int v = 0; v < 6; v++) voiceClamped[v] = (in.voice[v] > 100) ? 100 : in.voice[v];
    u8 persClamped[5];
    for (int p = 0; p < 5; p++) persClamped[p] = (in.personality[p] < 1) ? 1 : ((in.personality[p] > 8) ? 8 : in.personality[p]);
    file->write(getMiiFieldOffset(reg, slot, 0x1D7A, 0x1D4A), voiceClamped, 6, &bw);
    file->write(getMiiFieldOffset(reg, slot, 0x1D80, 0x1D50), persClamped, 5, &bw);

    // Favorite / Disliked Foods + Mii Eaten/Discovered Food Bitmask Sync (0x1F30..0x1F4F US/EU, 0x1E30..0x1E4F JP)
    {
        struct FoodFieldSpec {
            u8 bit;
            u64 usOff;
            u64 jpOff;
            u16 val;
            bool alwaysSyncEaten; // Fav #1..#3 are always discovered once populated (#74)
        };
        const FoodFieldSpec specs[7] = {
            { 0, 0x2298, 0x2198, in.superFavFood,   false },
            { 1, 0x229C, 0x219C, in.allTimeFavFood, false },
            { 2, 0x22A0, 0x21A0, in.favFood1,       true  },
            { 3, 0x22A2, 0x21A2, in.favFood2,       true  },
            { 4, 0x22A4, 0x21A4, in.favFood3,       true  },
            { 5, 0x229E, 0x219E, in.worstFood,      false },
            { 6, 0x229A, 0x219A, in.worstEverFood,  false },
        };
        for (int f = 0; f < 7; f++) {
            bool isDirty = (in.foodsDirtyMask & (u8)(1u << specs[f].bit)) != 0;
            if (!isDirty && !specs[f].alwaysSyncEaten) continue;
            u16 fval = specs[f].val;
            bool validF = (reg == REGION_US || reg == REGION_EU)
                              ? isValidFoodMsbtId(reg, fval)
                              : (fval == 0xFFFF || fval < 400);
            if (!validF) continue;
            if (isDirty) {
                file->write(getMiiFieldOffset(reg, slot, specs[f].usOff, specs[f].jpOff), &fval, 2, &bw);
            }
            if (fval != 0xFFFF && (reg == REGION_US || reg == REGION_EU)) {
                int packedF = foodMsbtToPackedSlot(reg, fval);
                if (packedF >= 0 && packedF < 256) {
                    u64 eOff = getMiiFieldOffset(reg, slot, 0x1F30 + (u64)(packedF / 8), 0x1E30 + (u64)(packedF / 8));
                    u8 eByte = 0;
                    file->read(eOff, &eByte, 1, &br);
                    u8 mask = (u8)(1u << (packedF % 8));
                    if ((eByte & mask) == 0) {
                        eByte |= mask;
                        file->write(eOff, &eByte, 1, &bw);
                    }
                }
            }
        }
    }

    updateMiiCfsdChecksum(file, reg, slot);

    if (archive && archive->get() != 0) archive->commit();
}

static inline bool exportMiiTlmii(SafeFile* file, SaveRegion reg, int slot, const char* path) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return false;
    u32 stride = getMiiStride(reg);
    std::vector<u8> buf(stride, 0);
    u32 br = 0;
    if (R_FAILED(file->read(getMiiTableBase(reg) + (u64)slot * stride, buf.data(), stride, &br)) || br != stride) return false;
#ifndef HOST_TEST
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/tlse", 0777);
    mkdir("sdmc:/3ds/tlse/miis", 0777);
#endif
    FILE* out = fopen(path, "wb");
    if (!out) return false;
    fwrite(buf.data(), 1, stride, out);
    fclose(out);
    return true;
}

static inline bool importMiiTlmii(SafeFile* file, SafeArchive* archive, SaveRegion reg, int slot, const char* path) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return false;
    u32 stride = getMiiStride(reg);
    FILE* in = fopen(path, "rb");
    if (!in) return false;
    std::vector<u8> buf(stride, 0);
    size_t r = fread(buf.data(), 1, stride, in);
    fclose(in);
    if (r != stride) return false;
    u32 bw = 0;
    file->write(getMiiTableBase(reg) + (u64)slot * stride, buf.data(), stride, &bw);
    if (archive && archive->get() != 0) archive->commit();
    return true;
}

static inline bool exportAllMiisTlamii(SafeFile* file, SaveRegion reg, const char* path) {
    if (!file || !file->isOpen() || !path) return false;
    u32 stride = getMiiStride(reg);
    size_t totalBytes = (size_t)MAX_MIIS * (size_t)stride;
    std::vector<u8> buf(totalBytes, 0);
    u32 br = 0;
    if (R_FAILED(file->read(getMiiTableBase(reg), buf.data(), (u32)totalBytes, &br)) || br != totalBytes) return false;
#ifndef HOST_TEST
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/tlse", 0777);
    mkdir("sdmc:/3ds/tlse/miis", 0777);
#endif
    FILE* out = fopen(path, "wb");
    if (!out) return false;
    size_t written = fwrite(buf.data(), 1, totalBytes, out);
    fclose(out);
    return (written == totalBytes);
}

static inline bool importAllMiisTlamii(SafeFile* file, SafeArchive* archive, SaveRegion reg, const char* path) {
    if (!file || !file->isOpen() || !path) return false;
    u32 stride = getMiiStride(reg);
    size_t totalBytes = (size_t)MAX_MIIS * (size_t)stride;
    FILE* in = fopen(path, "rb");
    if (!in) return false;
    fseek(in, 0, SEEK_END);
    long fileSize = ftell(in);
    fseek(in, 0, SEEK_SET);
    if (fileSize != (long)totalBytes) {
        fclose(in);
        return false;
    }
    std::vector<u8> buf(totalBytes, 0);
    size_t r = fread(buf.data(), 1, totalBytes, in);
    fclose(in);
    if (r != totalBytes) return false;
    u32 bw = 0;
    file->write(getMiiTableBase(reg), buf.data(), (u32)totalBytes, &bw);
    if (archive && archive->get() != 0) archive->commit();
    return (bw == totalBytes);
}

static inline int findFirstEmptyMiiSlot(SafeFile* file, SaveRegion reg) {
    if (!file || !file->isOpen()) return -1;
    for (int i = 0; i < MAX_MIIS; i++) {
        u8 regFlag = 0;
        u32 br = 0;
        file->read(getMiiFieldOffset(reg, i, 0x22C8, 0x21C8), &regFlag, 1, &br);
        if (regFlag != 1) return i;
    }
    return -1;
}

static inline int cloneMiiSlot(SafeFile* file, SafeArchive* archive, SaveRegion reg, int srcSlot) {
    if (!file || !file->isOpen() || srcSlot < 0 || srcSlot >= MAX_MIIS) return -1;
    u8 srcReg = 0;
    u32 br = 0;
    file->read(getMiiFieldOffset(reg, srcSlot, 0x22C8, 0x21C8), &srcReg, 1, &br);
    if (srcReg != 1) return -1;

    int dstSlot = findFirstEmptyMiiSlot(file, reg);
    if (dstSlot < 0) return -1;

    u32 stride = getMiiStride(reg);
    std::vector<u8> buf(stride, 0);
    u64 base = getMiiTableBase(reg);
    if (R_FAILED(file->read(base + (u64)srcSlot * stride, buf.data(), stride, &br)) || br != stride) return -1;

    u32 bw = 0;
    file->write(base + (u64)dstSlot * stride, buf.data(), stride, &bw);

    // Assign a free apartment room (0..99) so the clone does not collide with another Mii
    bool usedRooms[100] = {false};
    for (int i = 0; i < MAX_MIIS; i++) {
        if (i == dstSlot) continue;
        u8 rf = 0;
        file->read(getMiiFieldOffset(reg, i, 0x22C8, 0x21C8), &rf, 1, &br);
        if (rf == 1) {
            u8 rm = 0;
            file->read(getMiiFieldOffset(reg, i, 0x22A8, 0x21A8), &rm, 1, &br);
            if (rm < 100) usedRooms[rm] = true;
        }
    }
    u8 freeRoom = (u8)dstSlot;
    for (int r = 0; r < 100; r++) {
        if (!usedRooms[r]) { freeRoom = (u8)r; break; }
    }
    file->write(getMiiFieldOffset(reg, dstSlot, 0x22A8, 0x21A8), &freeRoom, 1, &bw);
    u8 regOne = 1;
    file->write(getMiiFieldOffset(reg, dstSlot, 0x22C8, 0x21C8), &regOne, 1, &bw);

    if (archive && archive->get() != 0) archive->commit();
    return dstSlot;
}

static inline bool deleteMiiSlot(SafeFile* file, SafeArchive* archive, SaveRegion reg, int slot) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return false;
    u8 regFlag = 0;
    u32 br = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x22C8, 0x21C8), &regFlag, 1, &br);
    if (regFlag != 1) return false;

    u32 stride = getMiiStride(reg);
    std::vector<u8> zeros(stride, 0);
    u32 bw = 0;
    file->write(getMiiTableBase(reg) + (u64)slot * stride, zeros.data(), stride, &bw);
    if (archive && archive->get() != 0) archive->commit();
    return (bw == stride);
}

// ── #79: Per-Mii Wardrobe & Eaten Foods Collections ──────────────────

struct MiiWardrobeData {
    u8 clothes[447];   // 0x1F70 + slot (JP 0x1E70): bitmask of owned colors (bits 0..validColors-1)
    u8 hats[219];      // 0x2168 + slot (JP 0x2068): bitmask of owned colors (bits 0..validColors-1)
    u8 interiors[13];  // 0x1F59 + (slot/8) (JP 0x1E59): 102 bits (0..101)
    u8 eatenFoods[32]; // 0x1F30 + (slot/8) (JP 0x1E30): 231 bits (0..230)
};

static inline void readMiiWardrobe(SafeFile* file, SaveRegion reg, int slot, MiiWardrobeData& out) {
    memset(&out, 0, sizeof(out));
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return;
    u32 br = 0;
    file->read(getMiiFieldOffset(reg, slot, 0x1F70, 0x1E70), out.clothes, 447, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x2168, 0x2068), out.hats, 219, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1F59, 0x1E59), out.interiors, 13, &br);
    file->read(getMiiFieldOffset(reg, slot, 0x1F30, 0x1E30), out.eatenFoods, 32, &br);
}

static inline void writeMiiWardrobeClothes(SafeFile* file, SafeArchive* archive, SaveRegion reg, int slot, const u8* clothes) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return;
    u32 bw = 0;
    file->write(getMiiFieldOffset(reg, slot, 0x1F70, 0x1E70), clothes, 447, &bw);
    if (archive && archive->get() != 0) archive->commit();
}

static inline void writeMiiWardrobeHats(SafeFile* file, SafeArchive* archive, SaveRegion reg, int slot, const u8* hats) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return;
    u32 bw = 0;
    file->write(getMiiFieldOffset(reg, slot, 0x2168, 0x2068), hats, 219, &bw);
    if (archive && archive->get() != 0) archive->commit();
}

static inline void writeMiiWardrobeInteriors(SafeFile* file, SafeArchive* archive, SaveRegion reg, int slot, const u8* interiors) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return;
    u32 bw = 0;
    file->write(getMiiFieldOffset(reg, slot, 0x1F59, 0x1E59), interiors, 13, &bw);
    if (archive && archive->get() != 0) archive->commit();
}

static inline void writeMiiEatenFoods(SafeFile* file, SafeArchive* archive, SaveRegion reg, int slot, const u8* eatenFoods) {
    if (!file || !file->isOpen() || slot < 0 || slot >= MAX_MIIS) return;
    u32 bw = 0;
    file->write(getMiiFieldOffset(reg, slot, 0x1F30, 0x1E30), eatenFoods, 32, &bw);
    if (archive && archive->get() != 0) archive->commit();
}

// Sanitize all registered Miis' wardrobes against BOTH valid color counts and the save file's Shop 0xFF sentinels.
// Strips any invalid color/item bits that could cause Tomodachi Life to reject the save as corrupted.
static inline int sanitizeAllMiiWardrobes(SafeFile* file, SafeArchive* archive, SaveRegion reg,
                                          u32 clothesShopBase, int clothesMax, const u8* clothesColorCounts,
                                          u32 hatsShopBase, int hatsMax, const u8* hatsColorCounts,
                                          u32 interiorsShopBase, int interiorsMax,
                                          u32 foodsShopBase, int foodsMax,
                                          int* outChecked = nullptr) {
    if (outChecked) *outChecked = 0;
    if (!file || !file->isOpen()) return 0;

    int cLim = (clothesMax > 447) ? 447 : clothesMax;
    int hLim = (hatsMax > 219) ? 219 : hatsMax;
    int iLim = (interiorsMax > 102) ? 102 : interiorsMax;
    int fLim = (foodsMax > 231) ? 231 : foodsMax;

    std::vector<u8> cShop((size_t)cLim * 8, 0xFF);
    std::vector<u8> hShop((size_t)hLim * 8, 0xFF);
    std::vector<u8> iShop((size_t)iLim, 0xFF);
    std::vector<u8> fShop((size_t)fLim, 0xFF);
    u32 br = 0;
    if (cLim > 0 && R_FAILED(file->read(clothesShopBase, cShop.data(), (u32)cShop.size(), &br))) return 0;
    if (hLim > 0 && R_FAILED(file->read(hatsShopBase, hShop.data(), (u32)hShop.size(), &br))) return 0;
    if (iLim > 0 && R_FAILED(file->read(interiorsShopBase, iShop.data(), (u32)iShop.size(), &br))) return 0;
    if (fLim > 0 && R_FAILED(file->read(foodsShopBase, fShop.data(), (u32)fShop.size(), &br))) return 0;

    u8 validClothes[447] = {0};
    for (int s = 0; s < cLim; s++) {
        int vc = (clothesColorCounts != nullptr && clothesColorCounts[s] > 0) ? (int)clothesColorCounts[s] : 8;
        if (vc > 8) vc = 8;
        u8 m = 0;
        for (int c = 0; c < vc; c++) {
            if (cShop[(size_t)s * 8 + c] != 0xFF) m |= (u8)(1u << c);
        }
        validClothes[s] = m;
    }
    u8 validHats[219] = {0};
    for (int s = 0; s < hLim; s++) {
        int vc = (hatsColorCounts != nullptr && hatsColorCounts[s] > 0) ? (int)hatsColorCounts[s] : 8;
        if (vc > 8) vc = 8;
        u8 m = 0;
        for (int c = 0; c < vc; c++) {
            if (hShop[(size_t)s * 8 + c] != 0xFF) m |= (u8)(1u << c);
        }
        validHats[s] = m;
    }
    u8 validInteriors[13] = {0};
    for (int s = 0; s < iLim; s++) {
        if (iShop[s] != 0xFF) validInteriors[s / 8] |= (u8)(1u << (s % 8));
    }
    u8 validFoods[32] = {0};
    for (int s = 0; s < fLim; s++) {
        if (fShop[s] != 0xFF) validFoods[s / 8] |= (u8)(1u << (s % 8));
    }
    // Preserve any bits beyond fLim..255 in eatenFoods? No, only 0..fLim-1 are valid foods;
    // mask only within 0..fLim-1 so unknown trailing bytes in 0x1F30+29..31 are untouched.
    int checked = 0;
    int fixedMiis = 0;
    for (int slot = 0; slot < MAX_MIIS; slot++) {
        u8 regFlag = 0;
        if (R_FAILED(file->read(getMiiFieldOffset(reg, slot, 0x22C8, 0x21C8), &regFlag, 1, &br)) || br != 1) continue;
        if (regFlag != 1) continue;
        checked++;

        MiiWardrobeData wd;
        readMiiWardrobe(file, reg, slot, wd);
        bool cDirty = false, hDirty = false, iDirty = false, fDirty = false;
        for (int s = 0; s < cLim; s++) {
            u8 nv = (u8)(wd.clothes[s] & validClothes[s]);
            if (nv != wd.clothes[s]) { wd.clothes[s] = nv; cDirty = true; }
        }
        for (int s = 0; s < hLim; s++) {
            u8 nv = (u8)(wd.hats[s] & validHats[s]);
            if (nv != wd.hats[s]) { wd.hats[s] = nv; hDirty = true; }
        }
        for (int b = 0; b < 13; b++) {
            u8 nv = (u8)(wd.interiors[b] & validInteriors[b]);
            if (nv != wd.interiors[b]) { wd.interiors[b] = nv; iDirty = true; }
        }
        for (int s = 0; s < fLim; s++) {
            if (fShop[s] == 0xFF && (wd.eatenFoods[s / 8] & (1u << (s % 8)))) {
                wd.eatenFoods[s / 8] &= (u8)~(1u << (s % 8));
                fDirty = true;
            }
        }
        // Always ensure currently equipped Clothes, Hat, and Interior are owned in this Mii's wardrobe (#86).
        // Prevents save corruption if a Mii is wearing a special/non-shop item (e.g. colorCounts == 0).
        if (reg == REGION_US || reg == REGION_EU) {
            u8 b11 = 0, b12 = 0;
            u16 eqCloth = 0xFFFF, eqHat = 0xFFFF, eqInt = 0xFFFF;
            file->read(getMiiFieldOffset(reg, slot, 0x1D11, 0x1CE1), &b11, 1, &br);
            file->read(getMiiFieldOffset(reg, slot, 0x1D12, 0x1CE2), &b12, 1, &br);
            file->read(getMiiFieldOffset(reg, slot, 0x1D42, 0x1D12), &eqCloth, 2, &br);
            file->read(getMiiFieldOffset(reg, slot, 0x1D44, 0x1D14), &eqHat, 2, &br);
            file->read(getMiiFieldOffset(reg, slot, 0x1F20, 0x1E20), &eqInt, 2, &br);

            u8 cCol = (u8)(((b11 >> 6) & 0x03) | ((b12 & 0x01) << 2));
            u8 hCol = (u8)((b12 >> 2) & 0x07);

            int packedC = clothesMsbtToPackedSlot(eqCloth);
            if (packedC >= 0 && packedC < 447) {
                u8 bit = (u8)(1u << (cCol & 0x07));
                if ((wd.clothes[packedC] & bit) == 0) {
                    wd.clothes[packedC] |= bit;
                    cDirty = true;
                }
            }
            if (eqHat != 0xFFFF) {
                int packedH = hatMsbtToPackedSlot(eqHat);
                if (packedH >= 0 && packedH < 219) {
                    u8 bit = (u8)(1u << (hCol & 0x07));
                    if ((wd.hats[packedH] & bit) == 0) {
                        wd.hats[packedH] |= bit;
                        hDirty = true;
                    }
                }
            }
            if (eqInt >= 8) {
                int packedI = interiorMsbtToPackedSlot(eqInt);
                if (packedI >= 0 && packedI < 102) {
                    u8 bit = (u8)(1u << (packedI % 8));
                    if ((wd.interiors[packedI / 8] & bit) == 0) {
                        wd.interiors[packedI / 8] |= bit;
                        iDirty = true;
                    }
                }
            }
        }
        if (cDirty || hDirty || iDirty || fDirty) {
            u32 bw = 0;
            if (cDirty) file->write(getMiiFieldOffset(reg, slot, 0x1F70, 0x1E70), wd.clothes, 447, &bw);
            if (hDirty) file->write(getMiiFieldOffset(reg, slot, 0x2168, 0x2068), wd.hats, 219, &bw);
            if (iDirty) file->write(getMiiFieldOffset(reg, slot, 0x1F59, 0x1E59), wd.interiors, 13, &bw);
            if (fDirty) file->write(getMiiFieldOffset(reg, slot, 0x1F30, 0x1E30), wd.eatenFoods, 32, &bw);
            fixedMiis++;
        }
    }
    if (fixedMiis > 0 && archive && archive->get() != 0) archive->commit();
    if (outChecked) *outChecked = checked;
    return fixedMiis;
}
