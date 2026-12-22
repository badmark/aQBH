#include "blocklist.h"
#include <LittleFS.h>
#include <algorithm>
#include <cstring>

static constexpr uint32_t EHBL_MAGIC = 0x4548424C;
static constexpr const char* ALLOW_FILE = "/allowlist.txt";
static constexpr const char* BLOCK_FILE = "/blocklist.txt";

BlocklistManager gBlocklist;

uint64_t BlocklistManager::fnv1a64(const char* s, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    for (size_t i = 0; i < len; ++i) {
        uint8_t c = static_cast<uint8_t>(s[i]);
        if (c >= 'A' && c <= 'Z') c += 32;
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

std::string BlocklistManager::normalizeDomain(const char* raw) {
    if (!raw) return "";
    std::string out;
    out.reserve(64);
    while (*raw == ' ' || *raw == '\t' || *raw == '.') ++raw;
    for (; *raw; ++raw) {
        char c = *raw;
        if (c == '\r' || c == '\n' || c == ' ' || c == '\t') break;
        if (c >= 'A' && c <= 'Z') c += 32;
        out.push_back(c);
    }
    while (!out.empty() && out.back() == '.') out.pop_back();
    return out;
}

bool BlocklistManager::begin() {
    _mutex = xSemaphoreCreateMutex();

    // Load custom lists from LittleFS (partition label "littlefs" in partitions.csv)
    if (LittleFS.begin(true, "/littlefs", 10, "littlefs")) {
        loadCustomList(ALLOW_FILE, _customAllow);
        loadCustomList(BLOCK_FILE, _customBlock);
    } else {
        Serial.println("[Blocklist] Warning: LittleFS mount failed");
    }

    // Locate and map flash blocklist partition
    _part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, static_cast<esp_partition_subtype_t>(0x80), "blocklist");
    if (!_part) {
        Serial.println("[Blocklist] Warning: 'blocklist' partition not found");
        return false;
    }

    BlocklistHeader hdr{};
    if (esp_partition_read(_part, 0, &hdr, sizeof(hdr)) != ESP_OK) {
        Serial.println("[Blocklist] Error reading header");
        return false;
    }

    uint32_t maxEntries = (_part->size > sizeof(BlocklistHeader))
                              ? (_part->size - sizeof(BlocklistHeader)) / sizeof(uint64_t)
                              : 0;
    if (hdr.magic != EHBL_MAGIC || hdr.version != 1 || hdr.count == 0 || hdr.count > maxEntries) {
        Serial.printf("[Blocklist] No valid flash blocklist found (magic=0x%08X, count=%u)\n",
                      hdr.magic, hdr.count);
        return false;
    }

    _flashCount = hdr.count;
    _flashCrc32 = hdr.crc32;

    size_t mapSize = sizeof(BlocklistHeader) + static_cast<size_t>(_flashCount) * sizeof(uint64_t);
    const void* mappedPtr = nullptr;
    esp_err_t err = esp_partition_mmap(_part, 0, mapSize, ESP_PARTITION_MMAP_DATA, &mappedPtr, &_mmapHandle);
    if (err == ESP_OK && mappedPtr != nullptr) {
        _mappedHashes = reinterpret_cast<const uint64_t*>(static_cast<const uint8_t*>(mappedPtr) + sizeof(BlocklistHeader));
        Serial.printf("[Blocklist] Mapped %u domains in flash (zero-RAM mmap, CRC=0x%08X)\n",
                      _flashCount, _flashCrc32);
    } else {
        _mappedHashes = nullptr;
        Serial.printf("[Blocklist] Loaded %u domains (flash-read fallback, mmap err=%d)\n",
                      _flashCount, static_cast<int>(err));
    }
    return true;
}

void BlocklistManager::prepareForFlashWrite() {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    _flashCount = 0;
    if (_mappedHashes) {
        esp_partition_munmap(_mmapHandle);
        _mmapHandle = 0;
        _mappedHashes = nullptr;
    }
    if (_mutex) xSemaphoreGive(_mutex);
}

bool BlocklistManager::flashContainsHash(uint64_t target) const {
    if (_flashCount == 0) return false;
    uint32_t lo = 0;
    uint32_t hi = _flashCount;
    if (_mappedHashes) {
        while (lo < hi) {
            uint32_t mid = lo + ((hi - lo) >> 1);
            uint64_t v = _mappedHashes[mid];
            if (v == target) return true;
            if (v < target) lo = mid + 1;
            else hi = mid;
        }
        return false;
    }

    // Fallback: binary search using esp_partition_read
    while (lo < hi) {
        uint32_t mid = lo + ((hi - lo) >> 1);
        uint64_t v = 0;
        size_t offset = sizeof(BlocklistHeader) + static_cast<size_t>(mid) * sizeof(uint64_t);
        if (esp_partition_read(_part, offset, &v, sizeof(v)) != ESP_OK) return false;
        if (v == target) return true;
        if (v < target) lo = mid + 1;
        else hi = mid;
    }
    return false;
}

bool BlocklistManager::listMatchesDomain(const std::vector<std::string>& list, const std::string& domain) const {
    if (list.empty()) return false;
    // Check exact match and parent domains
    size_t pos = 0;
    while (true) {
        std::string sub = domain.substr(pos);
        if (std::binary_search(list.begin(), list.end(), sub)) {
            return true;
        }
        size_t dot = domain.find('.', pos);
        if (dot == std::string::npos) break;
        pos = dot + 1;
        if (domain.find('.', pos) == std::string::npos) break; // don't match bare TLD
    }
    return false;
}

BlockDecision BlocklistManager::checkDomain(const char* rawDomain, bool blockingActive) const {
    std::string domain = normalizeDomain(rawDomain);
    if (domain.empty()) return DECISION_ALLOWED;

    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    bool customAllowed = listMatchesDomain(_customAllow, domain);
    bool customBlocked = !customAllowed && blockingActive && listMatchesDomain(_customBlock, domain);
    if (_mutex) xSemaphoreGive(_mutex);

    if (customAllowed) return DECISION_ALLOWED_CUSTOM;
    if (!blockingActive) return DECISION_ALLOWED_PAUSED;
    if (customBlocked) return DECISION_BLOCKED_CUSTOM;

    // Check flash blocklist for exact domain and parent domains
    const char* p = domain.c_str();
    size_t len = domain.size();
    while (true) {
        uint64_t h = fnv1a64(p, len);
        if (flashContainsHash(h)) {
            return DECISION_BLOCKED_LIST;
        }
        const char* dot = strchr(p, '.');
        if (!dot) break;
        p = dot + 1;
        len = domain.c_str() + domain.size() - p;
        if (!strchr(p, '.')) break; // stop before bare TLD
    }

    return DECISION_ALLOWED;
}

void BlocklistManager::loadCustomList(const char* path, std::vector<std::string>& out) {
    out.clear();
    if (!LittleFS.exists(path)) return;
    File f = LittleFS.open(path, "r");
    if (!f) return;
    while (f.available()) {
        String line = f.readStringUntil('\n');
        std::string d = normalizeDomain(line.c_str());
        if (!d.empty()) out.push_back(d);
    }
    f.close();
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
}

bool BlocklistManager::saveCustomList(const char* path, const std::vector<std::string>& list) const {
    File f = LittleFS.open(path, "w");
    if (!f) return false;
    for (const auto& d : list) {
        f.println(d.c_str());
    }
    f.close();
    return true;
}

bool BlocklistManager::addCustomBlock(const String& raw) {
    std::string d = normalizeDomain(raw.c_str());
    if (d.empty() || d.find('.') == std::string::npos) return false;
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    auto it = std::lower_bound(_customBlock.begin(), _customBlock.end(), d);
    if (it == _customBlock.end() || *it != d) {
        _customBlock.insert(it, d);
    }
    bool ok = saveCustomList(BLOCK_FILE, _customBlock);
    if (_mutex) xSemaphoreGive(_mutex);
    return ok;
}

bool BlocklistManager::removeCustomBlock(const String& raw) {
    std::string d = normalizeDomain(raw.c_str());
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    auto it = std::lower_bound(_customBlock.begin(), _customBlock.end(), d);
    if (it != _customBlock.end() && *it == d) {
        _customBlock.erase(it);
    }
    bool ok = saveCustomList(BLOCK_FILE, _customBlock);
    if (_mutex) xSemaphoreGive(_mutex);
    return ok;
}

bool BlocklistManager::addCustomAllow(const String& raw) {
    std::string d = normalizeDomain(raw.c_str());
    if (d.empty() || d.find('.') == std::string::npos) return false;
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    auto it = std::lower_bound(_customAllow.begin(), _customAllow.end(), d);
    if (it == _customAllow.end() || *it != d) {
        _customAllow.insert(it, d);
    }
    bool ok = saveCustomList(ALLOW_FILE, _customAllow);
    if (_mutex) xSemaphoreGive(_mutex);
    return ok;
}

bool BlocklistManager::removeCustomAllow(const String& raw) {
    std::string d = normalizeDomain(raw.c_str());
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    auto it = std::lower_bound(_customAllow.begin(), _customAllow.end(), d);
    if (it != _customAllow.end() && *it == d) {
        _customAllow.erase(it);
    }
    bool ok = saveCustomList(ALLOW_FILE, _customAllow);
    if (_mutex) xSemaphoreGive(_mutex);
    return ok;
}

std::vector<std::string> BlocklistManager::getCustomBlocks() const {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    auto copy = _customBlock;
    if (_mutex) xSemaphoreGive(_mutex);
    return copy;
}

std::vector<std::string> BlocklistManager::getCustomAllows() const {
    if (_mutex) xSemaphoreTake(_mutex, portMAX_DELAY);
    auto copy = _customAllow;
    if (_mutex) xSemaphoreGive(_mutex);
    return copy;
}
