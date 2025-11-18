#include "ssd_sn_config.h"
#include <fstream>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cctype>

// 简单的YAML解析辅助函数
namespace {
    std::string trim(const std::string& str) {
        size_t start = str.find_first_not_of(" \t");
        if (start == std::string::npos) return "";
        size_t end = str.find_last_not_of(" \t");
        return str.substr(start, end - start + 1);
    }

    std::string unquote(const std::string& str) {
        if (str.length() >= 2 && str.front() == '"' && str.back() == '"') {
            return str.substr(1, str.length() - 2);
        }
        return str;
    }

    bool parseKeyValue(const std::string& line, std::string& key, std::string& value) {
        size_t colon = line.find(':');
        if (colon == std::string::npos) return false;

        key = trim(line.substr(0, colon));
        value = trim(line.substr(colon + 1));
        return true;
    }
}

// 嵌入的配置内容
const char* SNConfig::EMBEDDED_CONFIG =
"# SSD SN码工具配置文件\n"
"# 基准日期设置\n"
"base_date:\n"
"  year: 2025\n"
"  month: 11\n"
"  day: 1\n"
"# Base32字符集\n"
"base32_chars: \"0123456789ABCDEFGHIJKLMNOPQRSTUV\"\n"
"# PCB尺寸定义\n"
"pcb_sizes:\n"
"  0: \"手腕板及更小\"\n"
"  1: \"通用版型\"\n"
"  2: \"G2\"\n"
"  3: \"G2_SWP\"\n"
"  4: \"G2+\"\n"
"  5: \"M\"\n"
"  6: \"M_SWP\"\n"
"  7: \"M+\"\n"
"  8: \"L\"\n"
"# DRAM大小定义 (MB)，X表示DRAMLess\n"
"dram_sizes:\n"
"  X: -1\n"
"  0: 128\n"
"  1: 256\n"
"  2: 512\n"
"  3: 1024\n"
"  4: 2048\n"
"  5: 4096\n"
"  6: 8192\n"
"  7: 16384\n"
"# 封装类型定义\n"
"packages:\n"
"  0: \"EMMC/UFS\"\n"
"  A: \"BGA100\"\n"
"  B: \"BGA132/152\"\n"
"  C: \"BGA168\"\n"
"  D: \"BGA252/272\"\n"
"  F: \"BGA291\"\n"
"  G: \"BGA316\"\n"
"  H: \"BGA154\"\n"
"  I: \"BGA308\"\n"
"# 颗粒数量范围 (1-F 表示 1-15, G表示16)\n"
"chip_count:\n"
"  min: 1\n"
"  max: 16\n"
"# SN码格式说明\n"
"sn_format: \"S + 日期编码(3) + PCB尺寸(1) + DRAM大小(1) + 封装(1) + 颗粒数(1, 1-F/G)\"\n";

// 全局配置实例
std::unique_ptr<SNConfig> g_config;

SNConfig::SNConfig() {
    parseEmbeddedConfig();
}

void SNConfig::parseEmbeddedConfig() {
    std::istringstream configStream(EMBEDDED_CONFIG);
    std::string line;
    std::string currentSection;

    // 重置配置为默认值
    baseYear = 2025;
    baseMonth = 11;
    baseDay = 1;
    base32Chars = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
    pcbSizes.clear();
    dramSizes.clear();
    packages.clear();
    minChipCount = 1;
    maxChipCount = 16;
    snFormat = "S + 日期编码(3) + PCB尺寸(1) + DRAM大小(1) + 封装(1) + 颗粒数(1, 1-F/G)";

    while (std::getline(configStream, line)) {
        line = trim(line);

        // 跳过空行和注释
        if (line.empty() || line[0] == '#') continue;

        // 检查是否是节标题
        if (line.back() == ':') {
            currentSection = line.substr(0, line.length() - 1);
            continue;
        }

        // 解析键值对
        std::string key, value;
        if (parseKeyValue(line, key, value)) {
            value = unquote(value);

            if (currentSection == "base_date") {
                if (key == "year") baseYear = std::stoi(value);
                else if (key == "month") baseMonth = std::stoi(value);
                else if (key == "day") baseDay = std::stoi(value);
            }
            else if (currentSection == "") {
                if (key == "base32_chars") base32Chars = value;
                else if (key == "sn_format") snFormat = value;
            }
            else if (currentSection == "pcb_sizes") {
                try {
                    int code = std::stoi(key);
                    pcbSizes[code] = value;
                }
                catch (...) {
                    // 忽略无效的PCB尺寸代码
                }
            }
            else if (currentSection == "dram_sizes") {
                if (key.length() == 1) {
                    char code = key[0];
                    try {
                        int size = std::stoi(value);
                        dramSizes[code] = size;
                    }
                    catch (...) {
                        // 忽略无效的DRAM大小
                    }
                }
            }
            else if (currentSection == "packages") {
                // 对键进行去引号处理
                key = unquote(key);
                if (key.length() == 1) {
                    char code = key[0];
                    packages[code] = value;
                }
            }
            else if (currentSection == "chip_count") {
                if (key == "min") minChipCount = std::stoi(value);
                else if (key == "max") maxChipCount = std::stoi(value);
            }
        }
    }

    // 验证必要配置
    if (base32Chars.empty()) {
        throw ConfigException("Base32字符集不能为空");
    }
    if (pcbSizes.empty()) {
        throw ConfigException("PCB尺寸定义不能为空");
    }
    if (dramSizes.empty()) {
        throw ConfigException("DRAM大小定义不能为空");
    }
    if (packages.empty()) {
        throw ConfigException("封装定义不能为空");
    }
}

bool SNConfig::isValidPCBSize(int size) const {
    return pcbSizes.find(size) != pcbSizes.end();
}

bool SNConfig::isValidDRAMCode(char code) const {
    return dramSizes.find(std::toupper(code)) != dramSizes.end();
}

bool SNConfig::isValidPackage(char code) const {
    return packages.find(std::toupper(code)) != packages.end();
}

bool SNConfig::isValidChipCount(int count) const {
    return count >= minChipCount && count <= maxChipCount;
}

std::string SNConfig::getPCBSizeName(int size) const {
    auto it = pcbSizes.find(size);
    if (it != pcbSizes.end()) {
        return it->second;
    }
    return "未知尺寸";
}

std::string SNConfig::getDRAMSizeDesc(char code) const {
    auto it = dramSizes.find(std::toupper(code));
    if (it != dramSizes.end()) {
        if (it->second == -1) {
            return "DRAMLess";
        }
        else if (it->second < 1024) {
            return std::to_string(it->second) + "MB";
        }
        else {
            return std::to_string(it->second / 1024) + "GB";
        }
    }
    return "未知大小";
}

std::string SNConfig::getPackageName(char code) const {
    auto it = packages.find(std::toupper(code));
    if (it != packages.end()) {
        return it->second;
    }
    return "未知封装";
}

std::string SNConfig::getConfigInfo() const {
    std::stringstream info;
    info << "配置信息:\n";
    info << "  基准日期: " << baseYear << "-" << baseMonth << "-" << baseDay << "\n";
    info << "  PCB尺寸: " << pcbSizes.size() << " 种\n";
    info << "  DRAM大小: " << dramSizes.size() << " 种\n";
    info << "  封装类型: " << packages.size() << " 种\n";
    info << "  颗粒数量范围: " << minChipCount << " - " << maxChipCount << " (1-F/G)\n";
    info << "  SN码格式: " << snFormat << "\n";
    return info.str();
}

std::string SNConfig::getRawConfig() const {
    return EMBEDDED_CONFIG;
}

void initConfig() {
    g_config = std::make_unique<SNConfig>();
}