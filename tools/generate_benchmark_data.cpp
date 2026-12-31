// 纯 C++17 合成压测数据生成器：一键生成 10,000 配件 × 100,000 单 × 500,000 明细 + 校验和
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace std;
namespace fs = std::filesystem;

static const vector<pair<string, string>> kPartTypes = {
    {"不锈钢合页", "304-4寸"},
    {"重型静音导轨", "450mm-三节"},
    {"缓冲液压铰链", "110度-直臂"},
    {"气压支撑杆", "120N-银灰"},
    {"防松法兰螺母", "M8-304"},
    {"内六角圆柱螺钉", "M6x25"},
    {"工业脚轮", "3寸-带刹车"},
    {"铝合金拉手", "160mm-拉丝"},
    {"偏心连接件", "三合一-15mm"},
    {"磁性门碰", "强磁-不锈钢"},
    {"角码加固片", "40x40-加厚"},
    {"静音滑轮组件", "双轴承-尼龙"},
};

static string FormatId(const string &prefix, int num, int width) {
    ostringstream oss;
    oss << prefix << setw(width) << setfill('0') << num;
    return oss.str();
}

static long long ParseDigits(const string &s) {
    long long v = 0;
    for (char c : s) {
        if (c >= '0' && c <= '9') {
            v = v * 10 + (c - '0');
        }
    }
    return v;
}

static void PrintUsage(const char *prog) {
    cout << "用法: " << prog << " [--out <目录>] [--seed <种子>] [--parts <配件数>] [--orders <单数>] [--lines-per-order <每单明细数>]\n";
}

int main(int argc, char *argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    string outDirStr = "data/benchmark_large";
    uint64_t seed = 20261231ULL;
    int numParts = 10000;
    int numOrders = 100000;
    int linesPerOrder = 5;

    for (int i = 1; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "--out" && i + 1 < argc) {
            outDirStr = argv[++i];
        } else if (arg == "--seed" && i + 1 < argc) {
            seed = stoull(argv[++i]);
        } else if (arg == "--parts" && i + 1 < argc) {
            numParts = stoi(argv[++i]);
        } else if (arg == "--orders" && i + 1 < argc) {
            numOrders = stoi(argv[++i]);
        } else if (arg == "--lines-per-order" && i + 1 < argc) {
            linesPerOrder = stoi(argv[++i]);
        } else if (arg == "-h" || arg == "--help") {
            PrintUsage(argv[0]);
            return 0;
        } else {
            cerr << "未知参数: " << arg << "\n";
            PrintUsage(argv[0]);
            return 1;
        }
    }

    if (numParts <= 0 || numOrders <= 0 || linesPerOrder <= 0) {
        cerr << "参数必须为正整数！\n";
        return 1;
    }

    fs::path outDir(outDirStr);
    error_code ec;
    fs::create_directories(outDir, ec);
    if (ec) {
        cerr << "创建目录失败: " << outDirStr << " (" << ec.message() << ")\n";
        return 1;
    }

    mt19937_64 rng(seed);

    // 1. 生成乱序的配件编码与固定货位映射
    vector<string> partIds(numParts);
    vector<string> locIds(numParts);
    vector<long long> locNums(numParts);
    for (int i = 0; i < numParts; ++i) {
        partIds[i] = FormatId("SP", i + 1, 5);
        locIds[i] = FormatId("SL", i + 1, 5);
    }
    shuffle(partIds.begin(), partIds.end(), rng);
    shuffle(locIds.begin(), locIds.end(), rng);

    uniform_int_distribution<int> stockDist(50, 500);
    {
        ofstream fi(outDir / "items.csv", ios::binary);
        if (!fi.is_open()) {
            cerr << "无法写入 items.csv\n";
            return 1;
        }
        fi << "part_id,name,spec,location_id,stock\n";
        for (int i = 0; i < numParts; ++i) {
            const auto &pt = kPartTypes[static_cast<size_t>(i) % kPartTypes.size()];
            locNums[i] = ParseDigits(locIds[i]);
            fi << partIds[i] << "," << pt.first << "-" << setw(5) << setfill('0') << (i + 1)
               << "," << pt.second << "," << locIds[i] << "," << stockDist(rng) << "\n";
        }
    }

    // 2. 生成领料单与 50 万条明细（35% 热点配件 + 65% 全量均匀分布）
    const int hotCount = min(500, numParts);
    uniform_int_distribution<int> hotDist(0, hotCount - 1);
    uniform_int_distribution<int> allDist(0, numParts - 1);
    uniform_int_distribution<int> pctDist(0, 99);
    uniform_int_distribution<int> qtyDist(1, 20);

    const long long totalLines = static_cast<long long>(numOrders) * linesPerOrder;
    const long long marks[4] = {5000LL, 50000LL, 500000LL, 1000000LL};
    long long markQty[4] = {0, 0, 0, 0};
    long long markCheck[4] = {0, 0, 0, 0};
    bool markHit[4] = {false, false, false, false};

    long long qtySum = 0;
    long long checksum = 0;
    long long lineIdx = 0;

    {
        ofstream fo(outDir / "orders.csv", ios::binary);
        ofstream fl(outDir / "lines.csv", ios::binary);
        if (!fo.is_open() || !fl.is_open()) {
            cerr << "无法写入 orders.csv 或 lines.csv\n";
            return 1;
        }
        fo << "order_id,line_name\n";
        fl << "order_id,part_id,qty\n";

        for (int oi = 1; oi <= numOrders; ++oi) {
            string oid = FormatId("SO", oi, 6);
            fo << oid << ",装配" << ((oi % 8) + 1) << "线\n";
            for (int k = 0; k < linesPerOrder; ++k) {
                int pIdx = (pctDist(rng) < 35) ? hotDist(rng) : allDist(rng);
                int qty = qtyDist(rng);
                fl << oid << "," << partIds[pIdx] << "," << qty << "\n";
                ++lineIdx;
                qtySum += qty;
                checksum += locNums[pIdx] * qty;
                for (int m = 0; m < 4; ++m) {
                    if (lineIdx == marks[m]) {
                        markQty[m] = qtySum;
                        markCheck[m] = checksum;
                        markHit[m] = true;
                    }
                }
            }
        }
    }

    // 3. 生成取消事件（按单数的 5%，上限 10,000 条）
    int cancelCount = min(10000, max(1, numOrders / 20));
    vector<int> orderIdx(numOrders);
    iota(orderIdx.begin(), orderIdx.end(), 1);
    shuffle(orderIdx.begin(), orderIdx.end(), rng);
    orderIdx.resize(cancelCount);
    sort(orderIdx.begin(), orderIdx.end());

    {
        ofstream fe(outDir / "events.csv", ios::binary);
        if (!fe.is_open()) {
            cerr << "无法写入 events.csv\n";
            return 1;
        }
        fe << "event_id,action,order_id\n";
        for (int i = 0; i < cancelCount; ++i) {
            fe << FormatId("SE", i + 1, 5) << ",取消," << FormatId("SO", orderIdx[i], 6) << "\n";
        }
    }

    // 4. 写出标准校验和文件，供 lookup_benchmark.exe 自动核对
    {
        ofstream fc(outDir / "expected_checksums.csv", ios::binary);
        if (!fc.is_open()) {
            cerr << "无法写入 expected_checksums.csv\n";
            return 1;
        }
        fc << "lines,qty_sum,location_checksum\n";
        for (int m = 0; m < 4; ++m) {
            if (markHit[m]) {
                fc << marks[m] << "," << markQty[m] << "," << markCheck[m] << "\n";
            }
        }
    }

    cout << "已生成纯 C++17 合成压测数据集: " << outDirStr << "\n";
    cout << "  parts=" << numParts << ", orders=" << numOrders
         << ", lines=" << totalLines << ", cancel_events=" << cancelCount << "\n";
    for (int m = 0; m < 4; ++m) {
        if (markHit[m]) {
            cout << "  scale " << setw(7) << marks[m]
                 << " lines -> qty_sum=" << markQty[m]
                 << ", checksum=" << markCheck[m] << "\n";
        }
    }
    return 0;
}
