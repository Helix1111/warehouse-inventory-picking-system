# 数据集说明（全部为原创合成测试数据）

本目录收录了 3 套原创合成的仓储业务测试数据集（可直接运行主程序全流程与三策略路线对比），另提供纯 **C++17** 工具用于一键生成 50 万行大规模压测数据及独立对拍校验任意新注入数据。

## 1. 内置数据集一览

| 目录 | 规模摘要 | 覆盖场景 |
| :--- | :--- | :--- |
| `data/sample_small/` | 1 库区 / 2 货架 / 6 配件 / 11 节点 / 12 通道 / 5 单 / 11 明细 / 1 取消事件 | 基础入库、关键词检索、单内/跨单合单、缺货整单拒绝（`O04`）、取消释放预占（`O02`） |
| `data/sample_standard/` | 2 库区 / 6 货架 / 24 配件 / 37 节点 / 45 通道 / 22 单 / 74 明细 / 2 取消事件 | 多批合单（每 3 单一批）、2 张缺货拒单（`W07`/`W14`）、2 次取消（`W05`/`W13`）及三策略路线对比 |
| `data/defense_test/` | 3 库区 / 6 货架 / 24 配件 / 37 节点 / 44 通道 / 18 单 / 64 明细 / 2 取消事件 | 跨三区新拓扑注入测试、菜单 10 全流程与账实守恒 `[ALL PASS]` 验证 |

## 2. 按需生成 50 万明细大规模压测数据（纯 C++17）

为保持仓库轻量化，约 11 MB 的大规模压测 CSV 未直接入库，编译并运行纯 C++17 生成器可在 1 秒内复现生成 `data/benchmark_large/`（10,000 配件 × 100,000 单 × 500,000 明细 + `expected_checksums.csv`）：

```powershell
g++ -O2 -std=c++17 -Wall -Wextra -Werror -Wpedantic -Wshadow -finput-charset=UTF-8 -fexec-charset=UTF-8 tools/generate_benchmark_data.cpp -o build/generate_benchmark_data.exe
.\build\generate_benchmark_data.exe
```

## 3. 对任意新注入数据集执行独立对拍校验（纯 C++17）

```powershell
g++ -O2 -std=c++17 -Wall -Wextra -Werror -Wpedantic -Wshadow -finput-charset=UTF-8 -fexec-charset=UTF-8 tools/verify_dataset.cpp -o build/verify_dataset.exe
.\build\verify_dataset.exe data/sample_small data/sample_standard data/defense_test
```

## 4. CSV 字段规范（UTF-8，带表头）

| 文件名 | 必填列（顺序固定） | 说明 |
| :--- | :--- | :--- |
| `items.csv` | `part_id,name,spec,location_id,stock` | 配件编码唯一，固定绑定货位，`stock` 为非负整数 |
| `nodes.csv` | `node_id,kind,zone,rack_id` | `kind` 取值：`出库口` / `路口` / `货位`（兼容空尾列与 UTF-8 BOM） |
| `aisles.csv` | `from_id,to_id,length` | 双向无向通道，`length` 为正整数距离（米） |
| `orders.csv` | `order_id,line_name` | 领料单单头信息 |
| `lines.csv` | `order_id,part_id,qty` | 领料明细，`qty` 为正整数 |
| `events.csv` | `event_id,action,order_id` | 可选文件，`action` 为 `取消` 时触发取消并释放预占 |
