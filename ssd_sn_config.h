#ifndef SSD_SN_CONFIG_H
#define SSD_SN_CONFIG_H

#include <string>
#include <map>
#include <memory>

// 配置异常类
class ConfigException : public std::exception {
private:
    std::string message;

public:
    ConfigException(const std::string& msg) : message(msg) {}
    const char* what() const noexcept override { return message.c_str(); }
};

// 配置类
class SNConfig {
private:
    // 嵌入的配置数据
    static const char* EMBEDDED_CONFIG;

    // 配置数据
    int baseYear, baseMonth, baseDay;
    std::string base32Chars;
    std::map<int, std::string> pcbSizes;
    std::map<char, int> dramSizes;
    std::map<char, std::string> packages;
    int minChipCount, maxChipCount;
    std::string snFormat;

    // 解析嵌入的配置
    void parseEmbeddedConfig();

public:
    SNConfig();

    // 获取配置
    int getBaseYear() const { return baseYear; }
    int getBaseMonth() const { return baseMonth; }
    int getBaseDay() const { return baseDay; }
    const std::string& getBase32Chars() const { return base32Chars; }
    const std::map<int, std::string>& getPCBSizes() const { return pcbSizes; }
    const std::map<char, int>& getDRAMSizes() const { return dramSizes; }
    const std::map<char, std::string>& getPackages() const { return packages; }
    int getMinChipCount() const { return minChipCount; }
    int getMaxChipCount() const { return maxChipCount; }
    const std::string& getSNFormat() const { return snFormat; }

    // 验证配置
    bool isValidPCBSize(int size) const;
    bool isValidDRAMCode(char code) const;
    bool isValidPackage(char code) const;
    bool isValidChipCount(int count) const;

    // 获取描述
    std::string getPCBSizeName(int size) const;
    std::string getDRAMSizeDesc(char code) const;
    std::string getPackageName(char code) const;

    // 获取配置信息
    std::string getConfigInfo() const;

    // 获取原始配置内容（用于调试）
    std::string getRawConfig() const;
};

// 全局配置实例
extern std::unique_ptr<SNConfig> g_config;

// 初始化配置
void initConfig();

#endif