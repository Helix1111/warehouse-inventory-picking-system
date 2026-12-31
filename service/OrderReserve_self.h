//任务三（独立开发初版）：领料单处理与库存预占
#pragma once
#include"model/Order.h"
#include"model/Lines.h"
#include"model/Events.h"
#include"model/LocationNode.h"
#include"model/Part.h"
#include"ds/SeqList.h"
#include"ds/LinkList.h"
#include"ds/LinkQueue.h"
#include"service/PartManager.h"
#include"service/LocationManager.h"
using namespace std;

const int MAXSIZE=32; //单张领料单最大明细条数

const int order_pending=0; //未提交状态
const int order_waiting=1; //已预占并在待拣队列中
const int order_rejected=2; //库存不足，整单拒绝
const int order_cancelled=3; //已取消并释放预占
const int order_picked=4; //已出队进入拣货流程

//缺货配件记录
struct ShortRecord{
    string part_id; //缺货配件编码
    int lack_qty; //缺口数量
};

//完整领料单记录（单头+明细数组+状态）
struct OrderRecord{
    Order base; //领料单基础信息（单号、生产线）
    lines items[MAXSIZE]; //领料明细数组
    int item_count; //当前明细条数
    int status; //当前领料单状态
};

//领料单与待拣队列管理器
struct OrderManager{
    LinkList<OrderRecord>orders; //领料单链表（支持动态增删）
    LinkQueue<string>wait_queue; //待拣领料单先进先出队列
};

//功能：初始化领料单链表与待拣队列；参数：om管理器；返回：无
void InitOrderManager(OrderManager &om);
//功能：清空链表与队列中的全部领料单；参数：om管理器；返回：无
void ClearOrderManager(OrderManager &om);
//功能：销毁链表与队列并释放内存；参数：om管理器；返回：无
void DestroyOrderManager(OrderManager &om);

//功能：从orders.csv和lines.csv加载领料单及明细；参数：om管理器,ordersPath单头路径,linesPath明细路径；返回：成功true/失败false
bool LoadOrderAndLines(OrderManager &om, const string &ordersPath, const string &linesPath);
//功能：从events.csv加载取消事件列表；参数：eventList事件输出表,eventsPath文件路径；返回：成功true/失败false
bool LoadEventsFromCSV(SqList<events> &eventList, const string &eventsPath);

//功能：按单号在链表中查找领料单记录；参数：om管理器,order_id单号；返回：节点数据指针，未找到返回nullptr
OrderRecord *FindOrderById(OrderManager &om, const string &order_id);
//功能：动态向链表尾插新增一条领料单；参数：om管理器,rec新领料单；返回：成功true/失败false
bool AddOrderRecord(OrderManager &om, const OrderRecord &rec);
//功能：从链表动态删除领料单（待拣单先取消释放预占，已出队单禁止删除）；参数：om管理器,pm库存管理器,order_id单号；返回：成功true/失败false
bool DeleteOrderById(OrderManager &om, PartManager &pm, const string &order_id);
//功能：核对领料单，整单足量则预占并入队，否则整单拒绝并输出缺口；参数：om,pm,order_id单号,shortages缺货输出表；返回：接受true/拒绝false
bool SubmitOrder(OrderManager &om, PartManager &pm, const string &order_id,SqList<ShortRecord> &shortages);
//功能：取消尚未拣货的领料单并释放预占（不自动重试旧缺货单）；参数：om,pm,order_id单号；返回：成功true/失败false
bool CancelOrder(OrderManager &om, PartManager &pm, const string &order_id);

//功能：按链表顺序依次接收全部领料单；参数：om,pm；返回：无
void SubmitAllOrders(OrderManager &om, PartManager &pm);
//功能：按事件表批量执行取消领料单操作；参数：om,pm,eventList事件表；返回：无
void ApplyCancelEvents(OrderManager &om, PartManager &pm, const SqList<events> &eventList);
