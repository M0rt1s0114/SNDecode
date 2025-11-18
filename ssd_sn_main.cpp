#include <iostream>
#include <string>
#include <chrono>
#include <stdexcept>
#include <iomanip>
#include <sstream>
#include <ctime>
#include <limits>
#include "ssd_sn_config.h"

class SSD_SN_Codec {
private:
    // 使用chrono库定义基准日期
    static std::chrono::system_clock::time_point getBaseDate() {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }

        std::tm base_tm = { 0 };
        base_tm.tm_year = g_config->getBaseYear() - 1900;
        base_tm.tm_mon = g_config->getBaseMonth() - 1;
        base_tm.tm_mday = g_config->getBaseDay();
        base_tm.tm_hour = 12;
        base_tm.tm_min = 0;
        base_tm.tm_sec = 0;

        std::time_t tt = std::mktime(&base_tm);
        return std::chrono::system_clock::from_time_t(tt);
    }

    // 辅助函数：将年月日转换为time_point
    static std::chrono::system_clock::time_point makeTimePoint(int year, int month, int day) {
        std::tm tm = { 0 };
        tm.tm_year = year - 1900;
        tm.tm_mon = month - 1;
        tm.tm_mday = day;
        tm.tm_hour = 12;

        std::time_t tt = std::mktime(&tm);
        return std::chrono::system_clock::from_time_t(tt);
    }

    // 辅助函数：将time_point转换为年月日
    static void extractDate(const std::chrono::system_clock::time_point& tp,
        int& year, int& month, int& day) {
        std::time_t tt = std::chrono::system_clock::to_time_t(tp);
        std::tm tm;

#ifdef _WIN32
        localtime_s(&tm, &tt);
#else
        localtime_r(&tt, &tm);
#endif

        year = tm.tm_year + 1900;
        month = tm.tm_mon + 1;
        day = tm.tm_mday;
    }

public:
    // 将日期转换为3位Base32编码
    static std::string dateToCode(int year, int month, int day) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }

        auto target_date = makeTimePoint(year, month, day);
        auto base_date = getBaseDate();

        auto duration = target_date - base_date;
        auto days = std::chrono::duration_cast<std::chrono::hours>(duration).count() / 24;

        if (days < 0 || days >= 32768) {
            throw std::invalid_argument("日期超出范围");
        }

        std::string code(3, '0');
        int days_val = static_cast<int>(days);
        const std::string& base32_chars = g_config->getBase32Chars();

        for (int i = 2; i >= 0; --i) {
            code[i] = base32_chars[days_val % base32_chars.length()];
            days_val /= static_cast<int>(base32_chars.length());
        }

        return code;
    }

    // 将3位Base32编码转换为日期
    static void codeToDate(const std::string& code, int& year, int& month, int& day) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }

        if (code.length() != 3) {
            throw std::invalid_argument("日期编码必须是3位字符");
        }

        const std::string& base32_chars = g_config->getBase32Chars();
        int days = 0;

        for (char c : code) {
            c = std::toupper(c);
            size_t pos = base32_chars.find(c);
            if (pos == std::string::npos) {
                throw std::invalid_argument("无效日期编码字符: " + std::string(1, c));
            }
            days = days * static_cast<int>(base32_chars.length()) + static_cast<int>(pos);
        }

        auto target_date = getBaseDate() + std::chrono::hours(days * 24);
        extractDate(target_date, year, month, day);
    }

    // DRAM大小编码
    static char dramSizeToCode(int size_mb) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }

        if (size_mb == -1) return 'X'; // DRAMLess

        // 查找匹配的DRAM大小
        for (const auto& dram : g_config->getDRAMSizes()) {
            if (dram.second == size_mb && dram.first != 'X') {
                return dram.first;
            }
        }

        throw std::invalid_argument("不支持的DRAM大小");
    }

    // DRAM代码转大小描述
    static std::string codeToDramSize(char code) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }
        return g_config->getDRAMSizeDesc(code);
    }

    // 获取封装名称
    static std::string getPackageName(char code) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }
        return g_config->getPackageName(code);
    }

    // 获取PCB尺寸名称
    static std::string getPCBSizeName(int size) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }
        return g_config->getPCBSizeName(size);
    }

    // 生成完整的SN码
    static std::string generateSNCode(int year, int month, int day,
        int pcb_size, int dram_size_mb,
        char package_code, int chip_count) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }

        // 验证输入
        if (!g_config->isValidPCBSize(pcb_size)) {
            throw std::invalid_argument("无效的PCB尺寸代码");
        }

        if (!g_config->isValidChipCount(chip_count)) {
            throw std::invalid_argument("颗粒个数超出范围 (1-16)");
        }

        if (!g_config->isValidPackage(package_code)) {
            throw std::invalid_argument("无效的封装代码");
        }

        char dram_code = dramSizeToCode(dram_size_mb);

        std::string sn_code = "S";

        // 日期部分
        sn_code += dateToCode(year, month, day);

        // PCB尺寸
        sn_code += std::to_string(pcb_size);

        // DRAM大小
        sn_code += dram_code;

        // 颗粒封装
        sn_code += std::toupper(package_code);

        // 颗粒个数 (1-F/G)
        if (chip_count <= 15) {
            if (chip_count < 10) {
                sn_code += '0' + chip_count;
            }
            else {
                sn_code += 'A' + (chip_count - 10);
            }
        }
        else if (chip_count == 16) {
            sn_code += 'G';  // 16个颗粒用G表示
        }

        return sn_code;
    }

    // 解析SN码
    static void parseSNCode(const std::string& sn_code,
        int& year, int& month, int& day,
        int& pcb_size, int& dram_size_mb,
        char& package_code, int& chip_count) {
        if (!g_config) {
            throw ConfigException("配置未初始化");
        }

        if (sn_code.length() != 8 || sn_code[0] != 'S') {
            throw std::invalid_argument("无效的SN码格式");
        }

        // 解析日期
        std::string date_code = sn_code.substr(1, 3);
        codeToDate(date_code, year, month, day);

        // 解析PCB尺寸
        pcb_size = sn_code[4] - '0';
        if (!g_config->isValidPCBSize(pcb_size)) {
            throw std::invalid_argument("无效的PCB尺寸代码");
        }

        // 解析DRAM大小
        char dram_code = sn_code[5];
        if (!g_config->isValidDRAMCode(dram_code)) {
            throw std::invalid_argument("无效的DRAM大小代码");
        }
        dram_size_mb = g_config->getDRAMSizes().at(std::toupper(dram_code));

        // 解析颗粒封装
        package_code = sn_code[6];
        if (!g_config->isValidPackage(package_code)) {
            throw std::invalid_argument("无效的封装代码");
        }

        // 解析颗粒个数 (1-F/G)
        char chip_char = sn_code[7];
        if (chip_char >= '1' && chip_char <= '9') {
            chip_count = chip_char - '0';
        }
        else if (chip_char >= 'A' && chip_char <= 'F') {
            chip_count = 10 + (chip_char - 'A');
        }
        else if (chip_char >= 'a' && chip_char <= 'f') {
            chip_count = 10 + (chip_char - 'a');
        }
        else if (chip_char == 'G' || chip_char == 'g') {
            chip_count = 16;  // G表示16个颗粒
        }
        else {
            throw std::invalid_argument("无效的颗粒个数代码");
        }

        if (!g_config->isValidChipCount(chip_count)) {
            throw std::invalid_argument("无效的颗粒个数");
        }
    }

    // 打印使用说明
    static void printUsage() {
        if (!g_config) {
            std::cout << "固态硬盘SN与固件号生成解析工具\n";
            std::cout << "SN码格式: S + 日期编码(3) + PCB尺寸(1) + DRAM大小(1) + 封装(1) + 颗粒数(1, 1-F/G)\n";
        }
        else {
            std::cout << "固态硬盘SN与固件号生成解析工具\n";
            std::cout << "SN码格式: " << g_config->getSNFormat() << "\n";
        }

        std::cout << "\n用法:\n";
        std::cout << "  生成SN码: SNDecode.exe generate <年> <月> <日> <PCB尺寸> <DRAM大小MB> <封装代码> <颗粒数>\n";
        std::cout << "  解析SN码: SNDecode.exe parse <SN码>\n";
        std::cout << "  查看配置: SNDecode.exe config\n";
        std::cout << "  查看原始配置: SNDecode.exe rawconfig\n";
        std::cout << "\n示例:\n";
        std::cout << "  生成(有DRAM): SNDecode.exe generate 2025 12 1 1 1024 A 4\n";
        std::cout << "  生成(DRAMLess): SNDecode.exe generate 2025 12 1 1 -1 A 4\n";
        std::cout << "  生成(16颗粒): SNDecode.exe generate 2025 12 1 1 1024 A 16\n";
        std::cout << "  解析: SNDecode.exe parse S01E1A4\n";
    }
};

// 交互式菜单函数
void showInteractiveMenu() {
    std::cout << "\n========================================\n";
    std::cout << "    固态硬盘SN与固件号生成解析工具\n";
    std::cout << "========================================\n";
    std::cout << "1. 生成SN或固件号\n";
    std::cout << "2. 解析SN或固件号\n";
    std::cout << "3. 查看配置信息\n";
    std::cout << "4. 退出程序\n";
    std::cout << "========================================\n";
    std::cout << "请选择操作 (1-4): ";
}

// 交互式生成SN码
void interactiveGenerate() {
    std::cout << "\n--- 生成SN码 ---\n";

    try {
        int year, month, day, pcb_size, dram_size_mb, chip_count;
        char package_code;

        // 获取生产日期
        std::cout << "请输入生产日期:\n";
        std::cout << "  年 (2025-2099): ";
        std::cin >> year;
        std::cout << "  月 (1-12): ";
        std::cin >> month;
        std::cout << "  日 (1-31): ";
        std::cin >> day;

        // 获取PCB尺寸
        std::cout << "\n请选择PCB尺寸:\n";
        for (const auto& pcb : g_config->getPCBSizes()) {
            std::cout << "  " << pcb.first << ": " << pcb.second << "\n";
        }
        std::cout << "PCB尺寸代码: ";
        std::cin >> pcb_size;

        // 获取DRAM大小
        std::cout << "\n请选择DRAM大小:\n";
        std::cout << "  -1: DRAMLess\n";
        for (const auto& dram : g_config->getDRAMSizes()) {
            if (dram.first != 'X' && dram.first != 'x') {
                std::cout << "  " << dram.second << ": " << SSD_SN_Codec::codeToDramSize(dram.first) << "\n";
            }
        }
        std::cout << "DRAM大小(MB, 输入-1表示DRAMLess): ";
        std::cin >> dram_size_mb;

        // 获取封装类型
        std::cout << "\n请选择封装类型:\n";
        for (const auto& pkg : g_config->getPackages()) {
            std::cout << "  " << pkg.first << ": " << pkg.second << "\n";
        }
        std::cout << "封装代码: ";
        std::cin >> package_code;

        // 获取颗粒数量
        std::cout << "\n请输入颗粒数量 (1-16): ";
        std::cin >> chip_count;

        // 生成SN码
        std::string sn_code = SSD_SN_Codec::generateSNCode(
            year, month, day, pcb_size, dram_size_mb, package_code, chip_count);

        std::cout << "\n========================================\n";
        std::cout << "生成的SN码: " << sn_code << "\n";
        std::cout << "========================================\n";

        // 显示详细信息
        std::cout << "\n详细信息:\n";
        std::cout << "  生产日期: " << std::setw(4) << std::setfill('0') << year << "-"
            << std::setw(2) << std::setfill('0') << month << "-"
            << std::setw(2) << std::setfill('0') << day << "\n";
        std::cout << "  PCB尺寸: " << pcb_size << " ("
            << SSD_SN_Codec::getPCBSizeName(pcb_size) << ")\n";

        char dram_code = SSD_SN_Codec::dramSizeToCode(dram_size_mb);
        std::cout << "  DRAM大小: " << SSD_SN_Codec::codeToDramSize(dram_code) << "\n";

        std::cout << "  颗粒封装: " << package_code << " ("
            << SSD_SN_Codec::getPackageName(package_code) << ")\n";
        std::cout << "  颗粒个数: " << chip_count << "\n";

    }
    catch (const std::exception& e) {
        std::cerr << "\n错误: " << e.what() << "\n";
    }

    // 清除输入缓冲区
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

// 交互式解析SN码
void interactiveParse() {
    std::cout << "\n--- 解析SN码 ---\n";

    try {
        std::string sn_code;
        std::cout << "请输入SN码: ";
        std::cin >> sn_code;

        int year, month, day, pcb_size, dram_size_mb, chip_count;
        char package_code;

        SSD_SN_Codec::parseSNCode(sn_code, year, month, day, pcb_size,
            dram_size_mb, package_code, chip_count);

        std::cout << "\n========================================\n";
        std::cout << "SN码: " << sn_code << "\n";
        std::cout << "========================================\n";

        std::cout << "\n解析结果:\n";
        std::cout << "  生产日期: " << std::setw(4) << std::setfill('0') << year << "-"
            << std::setw(2) << std::setfill('0') << month << "-"
            << std::setw(2) << std::setfill('0') << day << "\n";
        std::cout << "  PCB尺寸: " << pcb_size << " ("
            << SSD_SN_Codec::getPCBSizeName(pcb_size) << ")\n";

        if (dram_size_mb == -1) {
            std::cout << "  DRAM大小: DRAMLess\n";
        }
        else {
            std::cout << "  DRAM大小: " << dram_size_mb << "MB\n";
        }

        std::cout << "  颗粒封装: " << package_code << " ("
            << SSD_SN_Codec::getPackageName(package_code) << ")\n";
        std::cout << "  颗粒个数: " << chip_count << "\n";

    }
    catch (const std::exception& e) {
        std::cerr << "\n错误: " << e.what() << "\n";
    }

    // 清除输入缓冲区
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

int main(int argc, char* argv[]) {
    // 初始化配置
    try {
        initConfig();
    }
    catch (const ConfigException& e) {
        std::cerr << "配置初始化失败: " << e.what() << "\n";
        return 1;
    }

    // 如果有命令行参数，使用命令行模式
    if (argc > 1) {
        std::string command = argv[1];

        try {
            if (command == "generate" && argc == 9) {
                // 生成SN码模式
                int year = std::stoi(argv[2]);
                int month = std::stoi(argv[3]);
                int day = std::stoi(argv[4]);
                int pcb_size = std::stoi(argv[5]);
                int dram_size_mb = std::stoi(argv[6]);
                char package_code = argv[7][0];
                int chip_count = std::stoi(argv[8]);

                std::string sn_code = SSD_SN_Codec::generateSNCode(
                    year, month, day, pcb_size, dram_size_mb, package_code, chip_count);

                std::cout << "生成的SN码: " << sn_code << "\n";
            }
            else if (command == "parse" && argc == 3) {
                // 解析SN码模式
                std::string sn_code = argv[2];
                int year, month, day, pcb_size, dram_size_mb, chip_count;
                char package_code;

                SSD_SN_Codec::parseSNCode(sn_code, year, month, day, pcb_size,
                    dram_size_mb, package_code, chip_count);

                std::cout << "SN码: " << sn_code << "\n";
                std::cout << "生产日期: " << year << "-" << month << "-" << day << "\n";
                std::cout << "PCB尺寸: " << pcb_size << " ("
                    << SSD_SN_Codec::getPCBSizeName(pcb_size) << ")\n";

                if (dram_size_mb == -1) {
                    std::cout << "DRAM大小: DRAMLess\n";
                }
                else {
                    std::cout << "DRAM大小: " << dram_size_mb << "MB\n";
                }

                std::cout << "颗粒封装: " << package_code << " ("
                    << SSD_SN_Codec::getPackageName(package_code) << ")\n";
                std::cout << "颗粒个数: " << chip_count << "\n";
            }
            else if (command == "config" && argc == 2) {
                // 显示配置信息
                std::cout << g_config->getConfigInfo();
            }
            else if (command == "rawconfig" && argc == 2) {
                // 显示原始配置内容
                std::cout << "嵌入的配置内容:\n";
                std::cout << g_config->getRawConfig() << "\n";
            }
            else {
                SSD_SN_Codec::printUsage();
                return 1;
            }
        }
        catch (const std::exception& e) {
            std::cerr << "错误: " << e.what() << "\n";
            return 1;
        }

        return 0;
    }

    // 如果没有命令行参数，进入交互模式
    int choice = 0;
    do {
        showInteractiveMenu();
        std::cin >> choice;

        switch (choice) {
        case 1:
            interactiveGenerate();
            break;
        case 2:
            interactiveParse();
            break;
        case 3:
            std::cout << "\n" << g_config->getConfigInfo() << "\n";
            break;
        case 4:
            std::cout << "不要继续做硬盘啦，休息一下吧（\n";
            break;
        default:
            std::cout << "无效选择，请重新输入！\n";
            // 清除错误状态和输入缓冲区
            std::cin.clear();
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            break;
        }

        if (choice != 4) {
            std::cout << "\n按回车键继续...";
            std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
            std::cin.get();
        }
    } while (choice != 4);

    return 0;
}