#pragma once

#include <Arduino.h>
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include <esp_partition.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

enum BlockDecision : uint8_t {
    DECISION_ALLOWED = 0,
    DECISION_BLOCKED_LIST = 1,
    DECISION_BLOCKED_CUSTOM = 2,
    DECISION_ALLOWED_CUSTOM = 3,
    DECISION_ALLOWED_PAUSED = 4,
};

struct BlocklistHeader {
    uint32_t magic;
    uint32_t version;
    uint32_t count;
    uint32_t crc32;
};

class BlocklistManager {
public:
    bool begin();
    BlockDecision checkDomain(const char* domain, bool blockingActive) const;

    uint32_t flashCount() const { return _flashCount; }
    uint32_t flashCrc32() const { return _flashCrc32; }
    bool isMmapActive() const { return _mappedHashes != nullptr; }
    const esp_partition_t* partition() const { return _part; }
    void prepareForFlashWrite();

    bool addCustomBlock(const String& domain);
    bool removeCustomBlock(const String& domain);
    bool addCustomAllow(const String& domain);
    bool removeCustomAllow(const String& domain);

    std::vector<std::string> getCustomBlocks() const;
    std::vector<std::string> getCustomAllows() const;

    static uint64_t fnv1a64(const char* s, size_t len);
    static std::string normalizeDomain(const char* raw);

private:
    bool flashContainsHash(uint64_t h) const;
    bool listMatchesDomain(const std::vector<std::string>& list, const std::string& domain) const;
    void loadCustomList(const char* path, std::vector<std::string>& out);
    bool saveCustomList(const char* path, const std::vector<std::string>& list) const;

    const esp_partition_t* _part = nullptr;
    esp_partition_mmap_handle_t _mmapHandle = 0;
    const uint64_t* _mappedHashes = nullptr;
    uint32_t _flashCount = 0;
    uint32_t _flashCrc32 = 0;

    mutable SemaphoreHandle_t _mutex = nullptr;
    std::vector<std::string> _customBlock;
    std::vector<std::string> _customAllow;
};

extern BlocklistManager gBlocklist;
