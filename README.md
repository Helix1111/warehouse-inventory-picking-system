# Warehouse Inventory Management & Picking Optimization System

**企业仓储库存管理与拣货优化系统**（C++17 · 100% 自主底层数据结构实现）

面向离散制造五金配件仓库的库存管控、领料预占与多策略拣货路径优化系统。底层完全基于 **C++17** 自主实现全部 **10 个核心数据结构与算法**（无 STL 容器与算法依赖），并内置双版本领料引擎对比、选做全局最短巡回求解（Floyd + Held-Karp 状压 DP / 2-opt 兜底）、50 万明细查询基准实验以及答辩多数据源热切换与账实守恒一键检验端口。

> 完整学术论文见：[paper/基于自主数据结构与混合启发式算法的仓储库存与拣货优化系统设计与实现.docx](paper/基于自主数据结构与混合启发式算法的仓储库存与拣货优化系统设计与实现.docx)

---

## 核心特性与实测指标

* **100% 纯 C++17 编译零警告**：全项目 0 个 Python 依赖，主系统、大规模压测程序、50 万数据生成器与独立对拍校验器全部通过 `g++ -O2 -std=c++17 -Wall -Wextra -Werror -Wpedantic -Wshadow` 0 警告 0 错误编译。
* **大规模检索加速 `730.5x`**：10,000 配件 × 500,000 明细查询，自研 FNV-1a 开放定址哈希表（`m=20011`）5 轮中位数总耗时 **`16.7379 ms`** vs 顺序查找 **`12227.0301 ms`**（三档官方校验和 100% 吻合）。
* **领料单双版本对比提速 `59.7x`**：保留独立初版（`OrderReserve_self`）与优化版（`OderReserve_ai`，双哈希索引 + 尾指针 + 惰性删除 + 中点基准快排），同组 8 项正常/边界/异常用例通过率 **`50.0% → 100.0%`**，2,000 单/10,000 配件压测 **`944.503 ms → 15.822 ms`**。
* **三策略拣货路径同台优化**：
  * `standard`（7 批 / 474 件）：传统顺序 `850m / 68次` → AI 就近贪心 **`802m / 47次`**（距离 `-5.65%`，重复 `-30.88%`）→ 全局最优状压 DP **`774m / 48次`**（距离 `-8.94%`）。
  * `defense_test`（5 批 / 307 件）：传统顺序 `554m / 71次` → AI 就近贪心 **`527m / 54次`**（距离 `-4.87%`，重复 `-23.94%`）→ 全局最优状压 DP **`510m / 43次`**（距离 `-7.94%`，重复 `-39.44%`）。
* **8 项官方公开自测全过**：`P4-01 ~ P4-08` 一键验收 **`8 / 8 PASS`**。

---

## 系统总体架构

![系统四层总体架构与数据流图](benchmark/system_architecture.png)

## 大规模性能对比曲线

![顺序查找与哈希查找性能对比曲线](benchmark/performance_curve.png)

---

## 项目目录结构

```text
warehouse-inventory-picking-system/
├── ds/                         # 自主实现的 10 个核心数据结构与算法头文件
│   ├── SeqList.h               # 动态顺序表（2倍扩容）
│   ├── LinkList.h              # 带头结点单链表
│   ├── LinkStack.h             # 链栈（Dijkstra路径与TSP顺序回溯）
│   ├── LinkQueue.h             # 链队列（FIFO + 按条件移除）
│   ├── LocationTree.h          # 孩子-兄弟多叉树（库区->货架->货位）
│   ├── StringMatch.h           # BF 与 KMP(nextval) 串匹配
│   ├── Search.h                # 顺序查找与折半查找
│   ├── HashTable.h             # 64位 FNV-1a 线性探测开放定址哈希表
│   ├── Sort.h                  # 插入排序、中点基准快速排序、归并排序
│   └── AMGraph.h               # 邻接矩阵无向带权网（字典序择优Dijkstra + Floyd）
├── model/                      # 业务实体结构体（Part, LocationNode, Order, Lines, Events, PickBatch, RoutePlan）
├── service/                    # 五大核心业务模块
│   ├── PartManager.*           # 任务1：配件档案与三项并行库存数组管理
│   ├── LocationManager.*       # 任务2：货位层次树与 KMP 关键词检索
│   ├── OrderReserve_self.*     # 任务3（独立初版 V1）：领料单预占与取消释放
│   ├── OderReserve_ai.*        # 任务3（优化版 V2，namespace OrderReserveAI）
│   ├── PickMerge.*             # 任务4：FIFO 每3单合并拣货与货位升序清单
│   └── RoutePlanner.*          # 任务5：传统/AI就近/全局最优(Held-Karp+2-opt)三策略与出库确认
├── benchmark/                  # 大规模查询性能实验源码、30轮原始记录与实验图表
├── data/                       # 原创合成测试数据集（含字段规范 README）
│   ├── sample_small/           # 小样例测试集（6配件/11节点/5单/1取消）
│   ├── sample_standard/        # 标准双区测试集（24配件/37节点/45通道/22单/2取消）
│   ├── defense_test/           # 扩展三区测试集（24配件/37节点/44通道/18单/2取消）
│   └── README.md               # CSV 字段规范与数据集说明
├── tools/                      # 纯 C++17 辅助工程工具（零外部依赖）
│   ├── generate_benchmark_data.cpp  # 一键生成 1万配件×50万明细原创压测数据与校验和
│   └── verify_dataset.cpp           # 独立 STL 对拍校验器（校验任意新注入数据集正确性）
├── paper/                      # 标准中文学术论文 Word 稿（.docx）
├── main.cpp                    # 命令行交互菜单（0~10）、数据源热切换与全流程核验入口
├── ai_log.md                   # AI 辅助开发与代码审查记录
└── README.md                   # 项目说明文档
```

---

## 快速编译与运行

### 环境要求
* Windows 10 / 11（64 位）
* MinGW-w64 `g++`（支持 C++17 与 UTF-8 编码；全项目纯 C++17 编译，无任何其他语言依赖）

### 1. 编译并运行主系统
```powershell
mkdir -Force build | Out-Null
g++ -O2 -std=c++17 -Wall -Wextra -Werror -Wpedantic -Wshadow -finput-charset=UTF-8 -fexec-charset=UTF-8 -I. main.cpp service/PartManager.cpp service/LocationManager.cpp service/OrderReserve_self.cpp service/OderReserve_ai.cpp service/PickMerge.cpp service/RoutePlanner.cpp -o build/main.exe

# 默认载入小样例数据集启动（开源环境下自动加载 data/sample_small）
.\build\main.exe

# 或命令行直传任意规范数据目录启动
.\build\main.exe "data/sample_standard"
.\build\main.exe "data/defense_test"
```

### 2. 主菜单速览（`0 ~ 10`）
| 菜单编号 | 功能说明 |
| :---: | :--- |
| `1` | **数据源快速切换端口**：在 `sample_small` / `sample_standard` / `defense_test` 或自定义粘贴/拖拽目录间热切换（自动去引号、缺失 `events.csv` 容错） |
| `2 ~ 6` | **五大核心业务子菜单**：库存管理 / 货位检索 / 领料预占与动态增删 / 合单分批 / 三策略路径规划与核对出库 |
| `7` | **对比实验 1**：传统货位顺序 vs AI 就近贪心 vs 选做全局最优巡回（状压 DP）三方对比 |
| `8` | **对比实验 2**：任务三独立初版 V1 vs 优化改进版 V2（同组 8 用例通过率 + 一致性 + 2000 单压测） |
| `9` | **一键验收**：公开自测入口（需配齐本地课程测试样例；开源环境推荐直接使用菜单 10 核验全部原创数据集） |
| `10` | **一键全链路核验**：对当前载入数据源执行 5 步体检（数据连通性 → 双版本交叉对拍 → 合单守恒 → 路线逐边验算与最优性偏序 → 出库守恒 `[ALL PASS]`） |

### 3. 对任意新注入数据集做独立对拍校验（纯 C++17）
`tools/verify_dataset.cpp` 完全不复用 `ds/` 与 `service/`，基于标准库独立重算全部业务与路径最优性，适合答辩或新数据注入时双保险核验：
```powershell
g++ -O2 -std=c++17 -Wall -Wextra -Werror -Wpedantic -Wshadow -finput-charset=UTF-8 -fexec-charset=UTF-8 tools/verify_dataset.cpp -o build/verify_dataset.exe
.\build\verify_dataset.exe data/sample_small data/sample_standard data/defense_test
```

### 4. 生成并运行 50 万 / 100 万明细大规模基准程序（纯 C++17）
为保持仓库轻量化，大规模压测 CSV 未直接提交至 Git，全部 30 轮实测原始结果已保存在 [`benchmark/benchmark_results.csv`](benchmark/benchmark_results.csv)。可通过纯 C++17 工具一键生成 50 万或 100 万明细原创数据并自动核对校验和：
```powershell
g++ -O2 -std=c++17 -Wall -Wextra -Werror -Wpedantic -Wshadow -finput-charset=UTF-8 -fexec-charset=UTF-8 tools/generate_benchmark_data.cpp -o build/generate_benchmark_data.exe
# 默认生成 50 万明细（data/benchmark_large）
.\build\generate_benchmark_data.exe
# 或生成 100 万明细（data/benchmark_1m）
.\build\generate_benchmark_data.exe --out data/benchmark_1m --parts 10000 --orders 200000 --lines-per-order 5

g++ -O2 -std=c++17 -Wall -Wextra -Werror -Wpedantic -Wshadow -finput-charset=UTF-8 -fexec-charset=UTF-8 -I. benchmark/lookup_benchmark.cpp -o build/lookup_benchmark.exe
.\build\lookup_benchmark.exe
# 或指定 100 万数据集运行（支持 --rounds 与 --out）
.\build\lookup_benchmark.exe data/benchmark_1m --rounds 5 --out benchmark/benchmark_results_1m.csv
```
