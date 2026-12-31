//任务四：拣货批次与合并拣货明细模型
#pragma once
#include<string>
#include"ds/SeqList.h"
using namespace std;

const int MAX_BATCH_ORDERS=3; //每批最多合并的领料单数量

//单张领料单的配件分配明细
struct OrderAlloc{
    string order_id; //领料单号
    int qty; //分给该领料单的数量
};

//合并后的单条拣货清单项
struct PickItem{
    string location_id; //货位编号（排序关键字）
    string part_id; //配件编码
    string part_name; //配件名称
    int total_qty; //本批汇总应拣总数量
    OrderAlloc allocs[MAX_BATCH_ORDERS]; //各领料单分配明细
    int alloc_count; //分配明细条数
};

//一个完整拣货批次
struct PickBatch{
    int batch_id; //批次编号（从1开始）
    string order_ids[MAX_BATCH_ORDERS]; //本批包含的领料单号
    int order_count; //本批实际包含的领料单数（1~3）
    int total_pieces; //本批拣货总件数
    SqList<PickItem> items; //按货位编号升序排列的拣货清单
    bool confirmed; //是否已确认出库（供任务五防止重复扣减）
};
