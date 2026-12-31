// 任务三（AI辅助改进版）：高性能、高健壮性领料单处理与库存预占模块

#pragma once
#include <string>
#include "model/Order.h"
#include "model/Lines.h"
#include "model/Events.h"
#include "ds/SeqList.h"
#include "ds/LinkList.h"
#include "ds/LinkQueue.h"
#include "ds/HashTable.h"
#include "service/PartManager.h"
using namespace std;

namespace OrderReserveAI {

const int MAX_ORDER_ITEMS = 32;   // 单张领料单最大明细条数

// 领料单状态常量
const int ORDER_PENDING = 0;      // 已读入，未提交
const int ORDER_WAITING = 1;      // 已预占，待拣队列中
const int ORDER_REJECTED = 2;     // 库存不足，整单拒绝
const int ORDER_CANCELLED = 3;    // 已取消，已释放预占
const int ORDER_PICKED = 4;       // 已出队拣货/出库

// 缺货记录
struct ShortRecord {
    string part_id;  // 缺货配件编码
    int lack_qty;    // 缺口数量
};

// 领料单完整记录
struct OrderRecord {
    Order base;                     // 单号与生产线
    lines items[MAX_ORDER_ITEMS];   // 领料明细
    int item_count;                 // 明细条数
    int status;                     // 当前状态
};

// AI优化版领料单管理器（尾指针 O(1) 建表 + 双哈希索引 O(1) 查单/查配件 + 惰性删除队列 O(1) 取消）
struct OrderManager {
    LinkList<OrderRecord> orders;          // 全部领料单链表
    LNode<OrderRecord> *orders_tail;       // 链表尾指针（消除 O(N^2) 尾插退化）
    int order_count;                       // 领料单总数

    LinkQueue<string> wait_queue;          // 待拣领料单队列（支持惰性跳过已取消单号）
    int active_wait_count;                 // 当前有效待拣领料单数量

    HashTable<OrderRecord *> order_index;  // order_id -> OrderRecord* 哈希索引（O(1)查单）
    HashTable<int> part_index;             // part_id -> pm.parts 下标哈希索引（O(1)查配件）
    bool part_index_ready;                 // 配件哈希索引是否已同步
};

// 功能：初始化AI版管理器及双哈希表；参数：om管理器,orderHashSize单号哈希表长,partHashSize配件哈希表长；返回：无
void InitOrderManager(OrderManager &om, int orderHashSize = 20011, int partHashSize = 20011);
// 功能：清空链表、队列与单号哈希索引；参数：om管理器；返回：无
void ClearOrderManager(OrderManager &om);
// 功能：销毁链表、队列与双哈希表并释放内存；参数：om管理器；返回：无
void DestroyOrderManager(OrderManager &om);

// 功能：一次性建立 part_id -> pm数组下标 哈希表(O(P))；参数：om管理器,pm配件管理器；返回：无
void SyncPartIndex(OrderManager &om, const PartManager &pm);

// 功能：读取orders.csv与lines.csv并去重、O(1)挂载明细；参数：om,ordersPath,linesPath；返回：成功true/失败false
bool LoadOrderAndLines(OrderManager &om, const string &ordersPath, const string &linesPath);
// 功能：读取events.csv事件表；参数：eventList输出表,eventsPath路径；返回：成功true/失败false
bool LoadEventsFromCSV(SqList<events> &eventList, const string &eventsPath);

// 功能：O(1)按单号哈希查领料单；参数：om,order_id单号；返回：节点指针或nullptr
OrderRecord *FindOrderById(const OrderManager &om, const string &order_id);
// 功能：O(1)尾插动态新增领料单并更新索引；参数：om,rec新领料单；返回：成功true/失败false
bool AddOrderRecord(OrderManager &om, const OrderRecord &rec);
// 功能：动态删除领料单并维护哈希表；参数：om,pm,order_id单号；返回：成功true/失败false
bool DeleteOrderById(OrderManager &om, PartManager &pm, const string &order_id);
// 功能：O(K)整单校验预占并入队（安全解析数字、整单拒绝）；参数：om,pm,order_id,shortages缺口输出；返回：接受true/拒绝false
bool SubmitOrder(OrderManager &om, PartManager &pm, const string &order_id, SqList<ShortRecord> &shortages);
// 功能：O(K)原子释放预占并惰性取消队列节点；参数：om,pm,order_id单号；返回：成功true/失败false
bool CancelOrder(OrderManager &om, PartManager &pm, const string &order_id);

// 功能：先QuickSort按单号升序排序再逐张接单；参数：om,pm；返回：无
void SubmitAllOrders(OrderManager &om, PartManager &pm);
// 功能：批量执行取消事件；参数：om,pm,eventList；返回：无
void ApplyCancelEvents(OrderManager &om, PartManager &pm, const SqList<events> &eventList);

// 功能：获取当前有效待拣单数；参数：om；返回：有效待拣数量
int GetActiveWaitCount(const OrderManager &om);
// 功能：查看有效待拣队首（自动跳过已取消节点）；参数：om,outOrderId输出单号；返回：非空true/空false
bool PeekNextWaitingOrder(OrderManager &om, string &outOrderId);
// 功能：出队下一张有效待拣单并标记为已出队；参数：om,outOrderId输出单号；返回：成功true/空false
bool PopNextWaitingOrder(OrderManager &om, string &outOrderId);

}  // namespace OrderReserveAI
