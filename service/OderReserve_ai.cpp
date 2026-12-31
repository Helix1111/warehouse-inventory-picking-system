// 任务三（AI辅助改进版）：领料单处理与库存预占实现

#include "service/OderReserve_ai.h"
#include "ds/Sort.h"

#include <fstream>
#include <sstream>
using namespace std;

namespace OrderReserveAI {

// 清洗 CSV 字段（去 UTF-8 BOM 及首尾空白）
static string TrimAiCsvField(string s) {
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) {
        s.erase(0, 3);
    }
    size_t l = 0, r = s.size();
    while (l < r && (s[l] == ' ' || s[l] == '\t' || s[l] == '\r' || s[l] == '\n')) ++l;
    while (r > l && (s[r - 1] == ' ' || s[r - 1] == '\t' || s[r - 1] == '\r' || s[r - 1] == '\n')) --r;
    return s.substr(l, r - l);
}

// 安全解析正整数，避免 stoi 对非法字符串抛异常崩溃
static bool TryParsePositiveInt(const string &s, int &outVal) {
    if (s.empty()) return false;
    long long val = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        val = val * 10 + (c - '0');
        if (val > 2147483647LL) return false;
    }
    if (val <= 0) return false;
    outVal = (int)val;
    return true;
}

// O(1) 查配件下标（优先走哈希表，未同步时回退到顺序查找并自动校验一致性）
static int FastFindPartIndex(const OrderManager &om, const PartManager &pm, const string &part_id) {
    if (om.part_index_ready) {
        int idx = -1;
        if (SearchHash(om.part_index, part_id, idx)) {
            if (idx >= 0 && idx < pm.parts.length && pm.parts.elem[idx].part_id == part_id) {
                return idx;
            }
        }
        return -1;
    }
    return FindPartIndexById(pm, part_id);
}

// 直接按已定位下标增加预占，避免再次顺序查找
static bool ReserveByIndex(PartManager &pm, int idx, int qty) {
    if (idx < 0 || idx >= pm.parts.length || qty <= 0 || pm.avaliable_stock[idx] < qty) {
        return false;
    }
    pm.reserved_stock[idx] += qty;
    pm.avaliable_stock[idx] = pm.book_stock[idx] - pm.reserved_stock[idx];
    return true;
}

// 直接按已定位下标释放预占，避免再次顺序查找
static bool ReleaseByIndex(PartManager &pm, int idx, int qty) {
    if (idx < 0 || idx >= pm.parts.length || qty <= 0 || pm.reserved_stock[idx] < qty) {
        return false;
    }
    pm.reserved_stock[idx] -= qty;
    pm.avaliable_stock[idx] = pm.book_stock[idx] - pm.reserved_stock[idx];
    return true;
}

// 清空哈希表内容（复用原容量）
template <typename V>
static void ClearHashTable(HashTable<V> &HT) {
    for (int i = 0; i < HT.m; ++i) {
        HT.table[i].used = false;
        HT.table[i].key.clear();
    }
    HT.count = 0;
}

// 清理队头已经被取消的陈旧节点（惰性删除核心）
static void PurgeCancelledHead(OrderManager &om) {
    string headId;
    while (GetHead(om.wait_queue, headId)) {
        OrderRecord *rec = FindOrderById(om, headId);
        if (rec == nullptr || rec->status != ORDER_WAITING) {
            DeQueue(om.wait_queue, headId);
        } else {
            break;
        }
    }
}

void InitOrderManager(OrderManager &om, int orderHashSize, int partHashSize) {
    InitList(om.orders);
    om.orders_tail = om.orders;
    om.order_count = 0;
    InitQueue(om.wait_queue);
    om.active_wait_count = 0;
    InitHash(om.order_index, orderHashSize);
    InitHash(om.part_index, partHashSize);
    om.part_index_ready = false;
}

void ClearOrderManager(OrderManager &om) {
    ClearList(om.orders);
    om.orders_tail = om.orders;
    om.order_count = 0;
    string tmp;
    while (DeQueue(om.wait_queue, tmp)) {
    }
    om.active_wait_count = 0;
    ClearHashTable(om.order_index);
    om.part_index_ready = false;
}

void DestroyOrderManager(OrderManager &om) {
    DestroyList(om.orders);
    om.orders_tail = nullptr;
    om.order_count = 0;
    DestroyQueue(om.wait_queue);
    om.active_wait_count = 0;
    DestroyHash(om.order_index);
    DestroyHash(om.part_index);
    om.part_index_ready = false;
}

// 一次性建立 part_id -> 数组下标 哈希表（复杂度 O(P)）
void SyncPartIndex(OrderManager &om, const PartManager &pm) {
    if (pm.parts.length * 2 >= om.part_index.m) {
        int newSize = pm.parts.length * 2 + 11;
        DestroyHash(om.part_index);
        InitHash(om.part_index, newSize);
    } else {
        ClearHashTable(om.part_index);
    }
    for (int i = 0; i < pm.parts.length; ++i) {
        InsertHash(om.part_index, pm.parts.elem[i].part_id, i);
    }
    om.part_index_ready = true;
}

// O(1) 按单号查领料单
OrderRecord *FindOrderById(const OrderManager &om, const string &order_id) {
    OrderRecord *ptr = nullptr;
    if (SearchHash(om.order_index, order_id, ptr)) {
        return ptr;
    }
    return nullptr;
}

// 动态向链表尾插新增领料单并同步更新哈希索引（O(1)）
bool AddOrderRecord(OrderManager &om, const OrderRecord &rec) {
    if (rec.base.order_id.empty() || rec.item_count <= 0 || rec.item_count > MAX_ORDER_ITEMS) {
        return false;
    }
    if (FindOrderById(om, rec.base.order_id) != nullptr) {
        return false;
    }
    if ((om.order_count + 1) * 10 >= om.order_index.m * 7) {
        int newCap = om.order_index.m * 2 + 1;
        DestroyHash(om.order_index);
        InitHash(om.order_index, newCap);
        LNode<OrderRecord> *p = om.orders->next;
        while (p != nullptr) {
            InsertHash(om.order_index, p->data.base.order_id, &(p->data));
            p = p->next;
        }
    }
    LNode<OrderRecord> *node = new LNode<OrderRecord>;
    node->data = rec;
    node->data.status = ORDER_PENDING;
    node->next = nullptr;
    om.orders_tail->next = node;
    om.orders_tail = node;
    om.order_count++;
    InsertHash(om.order_index, node->data.base.order_id, &(node->data));
    return true;
}

// 从链表动态删除领料单（已出队拣货单禁止删除；待拣单先原子释放预占）
bool DeleteOrderById(OrderManager &om, PartManager &pm, const string &order_id) {
    OrderRecord *rec = FindOrderById(om, order_id);
    if (rec == nullptr || rec->status == ORDER_PICKED) {
        return false;
    }
    if (rec->status == ORDER_WAITING) {
        if (!CancelOrder(om, pm, order_id)) return false;
    }
    LNode<OrderRecord> *prev = om.orders;
    LNode<OrderRecord> *curr = om.orders->next;
    while (curr != nullptr && curr->data.base.order_id != order_id) {
        prev = curr;
        curr = curr->next;
    }
    if (curr == nullptr) return false;
    prev->next = curr->next;
    if (curr == om.orders_tail) om.orders_tail = prev;
    delete curr;
    om.order_count--;
    // 重建哈希索引以移除已删除键（避免线性探测断链）
    ClearHashTable(om.order_index);
    LNode<OrderRecord> *p = om.orders->next;
    while (p != nullptr) {
        InsertHash(om.order_index, p->data.base.order_id, &(p->data));
        p = p->next;
    }
    return true;
}

// 读取 orders.csv 与 lines.csv（O(1) 尾插 + O(1) 哈希挂载明细 + 防重复单号）
bool LoadOrderAndLines(OrderManager &om, const string &ordersPath, const string &linesPath) {
    ifstream fOrders(ordersPath);
    ifstream fLines(linesPath);
    if (!fOrders.is_open() || !fLines.is_open()) return false;

    ClearOrderManager(om);
    string line;

    // 1. 读取 orders.csv
    if (!getline(fOrders, line)) return false;
    while (getline(fOrders, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        Order base;
        if (!getline(ss, base.order_id, ',')) continue;
        if (!getline(ss, base.line_name, ',')) base.line_name = "";
        base.order_id = TrimAiCsvField(base.order_id);
        base.line_name = TrimAiCsvField(base.line_name);
        if (base.order_id.empty() || FindOrderById(om, base.order_id) != nullptr) {
            continue;  // 忽略空单号或重复单号
        }

        // 若订单数接近哈希表容量，按需翻倍重建索引
        if ((om.order_count + 1) * 10 >= om.order_index.m * 7) {
            int newCap = om.order_index.m * 2 + 1;
            DestroyHash(om.order_index);
            InitHash(om.order_index, newCap);
            LNode<OrderRecord> *p = om.orders->next;
            while (p != nullptr) {
                InsertHash(om.order_index, p->data.base.order_id, &(p->data));
                p = p->next;
            }
        }

        // O(1) 尾插新节点
        LNode<OrderRecord> *node = new LNode<OrderRecord>;
        node->data.base = base;
        node->data.item_count = 0;
        node->data.status = ORDER_PENDING;
        node->next = nullptr;
        om.orders_tail->next = node;
        om.orders_tail = node;
        ++om.order_count;

        InsertHash(om.order_index, base.order_id, &(node->data));
    }

    // 2. 读取 lines.csv，利用哈希表 O(1) 挂接到对应领料单
    if (!getline(fLines, line)) return false;
    while (getline(fLines, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        lines item;
        if (!getline(ss, item.order_id, ',')) continue;
        if (!getline(ss, item.part_id, ',')) continue;
        if (!getline(ss, item.qty, ',')) continue;
        item.order_id = TrimAiCsvField(item.order_id);
        item.part_id = TrimAiCsvField(item.part_id);
        item.qty = TrimAiCsvField(item.qty);

        OrderRecord *rec = FindOrderById(om, item.order_id);
        if (rec != nullptr && rec->item_count < MAX_ORDER_ITEMS) {
            rec->items[rec->item_count++] = item;
        }
    }
    return true;
}

// 读取 events.csv
bool LoadEventsFromCSV(SqList<events> &eventList, const string &eventsPath) {
    ifstream fin(eventsPath);
    if (!fin.is_open()) return false;

    ClearList(eventList);
    string line;
    if (!getline(fin, line)) return false;
    while (getline(fin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        events ev;
        if (!getline(ss, ev.event_id, ',')) continue;
        if (!getline(ss, ev.action, ',')) continue;
        if (!getline(ss, ev.order_id, ',')) continue;
        ev.event_id = TrimAiCsvField(ev.event_id);
        ev.action = TrimAiCsvField(ev.action);
        ev.order_id = TrimAiCsvField(ev.order_id);
        ListPushBack(eventList, ev);
    }
    return true;
}

// 提交领料单并原子预占（O(K)，K为单内明细条数）
bool SubmitOrder(OrderManager &om, PartManager &pm, const string &order_id, SqList<ShortRecord> &shortages) {
    ClearList(shortages);
    if (!om.part_index_ready) {
        SyncPartIndex(om, pm);
    }

    OrderRecord *rec = FindOrderById(om, order_id);
    if (rec == nullptr || rec->status != ORDER_PENDING || rec->item_count <= 0) {
        return false;
    }

    // 1. 校验数量合法性并合并本单内的重复配件
    string needPart[MAX_ORDER_ITEMS];
    int needQty[MAX_ORDER_ITEMS];
    int uniqueCount = 0;

    for (int i = 0; i < rec->item_count; ++i) {
        int q = 0;
        if (!TryParsePositiveInt(rec->items[i].qty, q)) {
            return false;  // 存在非法或非正数量，安全拒绝不崩溃
        }
        int pos = -1;
        for (int j = 0; j < uniqueCount; ++j) {
            if (needPart[j] == rec->items[i].part_id) {
                pos = j;
                break;
            }
        }
        if (pos == -1) {
            needPart[uniqueCount] = rec->items[i].part_id;
            needQty[uniqueCount] = q;
            ++uniqueCount;
        } else {
            needQty[pos] += q;
        }
    }

    // 2. O(1) 哈希查配件下标并汇总全部缺口
    int partIdxArr[MAX_ORDER_ITEMS];
    for (int i = 0; i < uniqueCount; ++i) {
        int idx = FastFindPartIndex(om, pm, needPart[i]);
        partIdxArr[i] = idx;
        if (idx == -1) {
            ListPushBack(shortages, ShortRecord{needPart[i], needQty[i]});
        } else if (pm.avaliable_stock[idx] < needQty[i]) {
            ListPushBack(shortages, ShortRecord{needPart[i], needQty[i] - pm.avaliable_stock[idx]});
        }
    }

    // 任一配件不足 -> 整单拒绝，绝不部分预占
    if (shortages.length > 0) {
        rec->status = ORDER_REJECTED;
        return false;
    }

    // 3. 全部足量 -> 直接按缓存下标 O(1) 原子预占并入队
    for (int i = 0; i < uniqueCount; ++i) {
        ReserveByIndex(pm, partIdxArr[i], needQty[i]);
    }
    rec->status = ORDER_WAITING;
    EnQueue(om.wait_queue, rec->base.order_id);
    ++om.active_wait_count;
    return true;
}

// 取消待拣领料单并原子释放预占（O(K) 哈希定位 + 队列惰性删除，无需 O(Q) 扫队列）
bool CancelOrder(OrderManager &om, PartManager &pm, const string &order_id) {
    if (!om.part_index_ready) {
        SyncPartIndex(om, pm);
    }

    OrderRecord *rec = FindOrderById(om, order_id);
    if (rec == nullptr || rec->status != ORDER_WAITING) {
        return false;
    }

    // 先合并并校验所有待释放数量，确保原子性
    int partIdxArr[MAX_ORDER_ITEMS];
    int relQty[MAX_ORDER_ITEMS];
    int uniqueCount = 0;

    for (int i = 0; i < rec->item_count; ++i) {
        int q = 0;
        if (!TryParsePositiveInt(rec->items[i].qty, q)) return false;
        int idx = FastFindPartIndex(om, pm, rec->items[i].part_id);
        if (idx == -1) return false;

        int pos = -1;
        for (int j = 0; j < uniqueCount; ++j) {
            if (partIdxArr[j] == idx) {
                pos = j;
                break;
            }
        }
        if (pos == -1) {
            partIdxArr[uniqueCount] = idx;
            relQty[uniqueCount] = q;
            ++uniqueCount;
        } else {
            relQty[pos] += q;
        }
    }

    for (int i = 0; i < uniqueCount; ++i) {
        if (pm.reserved_stock[partIdxArr[i]] < relQty[i]) {
            return false;  // 防御校验：防止把预占扣成负数
        }
    }

    // 统一释放预占并标记状态为已取消（队列中节点出队时自动跳过）
    for (int i = 0; i < uniqueCount; ++i) {
        ReleaseByIndex(pm, partIdxArr[i], relQty[i]);
    }
    rec->status = ORDER_CANCELLED;
    --om.active_wait_count;
    PurgeCancelledHead(om);
    return true;
}

// 按 order_id 升序接收全部领料单（用 QuickSort 排序，不依赖 CSV 原始顺序）
void SubmitAllOrders(OrderManager &om, PartManager &pm) {
    if (om.order_count <= 0) return;
    if (!om.part_index_ready) {
        SyncPartIndex(om, pm);
    }

    SqList<string> ids;
    InitList(ids, om.order_count);
    LNode<OrderRecord> *p = om.orders->next;
    while (p != nullptr) {
        ListPushBack(ids, p->data.base.order_id);
        p = p->next;
    }

    QuickSort(ids.elem, ids.length);

    SqList<ShortRecord> shortages;
    InitList(shortages);
    for (int i = 0; i < ids.length; ++i) {
        SubmitOrder(om, pm, ids.elem[i], shortages);
    }
    DestroyList(shortages);
    DestroyList(ids);
}

// 批量执行取消事件
void ApplyCancelEvents(OrderManager &om, PartManager &pm, const SqList<events> &eventList) {
    for (int i = 0; i < eventList.length; ++i) {
        if (eventList.elem[i].action == "取消") {
            CancelOrder(om, pm, eventList.elem[i].order_id);
        }
    }
}

int GetActiveWaitCount(const OrderManager &om) {
    return om.active_wait_count;
}

bool PeekNextWaitingOrder(OrderManager &om, string &outOrderId) {
    PurgeCancelledHead(om);
    return GetHead(om.wait_queue, outOrderId);
}

bool PopNextWaitingOrder(OrderManager &om, string &outOrderId) {
    PurgeCancelledHead(om);
    if (!DeQueue(om.wait_queue, outOrderId)) {
        return false;
    }
    OrderRecord *rec = FindOrderById(om, outOrderId);
    if (rec != nullptr && rec->status == ORDER_WAITING) {
        rec->status = ORDER_PICKED;
        --om.active_wait_count;
    }
    return true;
}

}  // namespace OrderReserveAI
