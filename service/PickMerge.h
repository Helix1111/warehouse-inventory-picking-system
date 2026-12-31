//任务四：领料单合并与拣货清单生成
#pragma once
#include<string>
#include"model/PickBatch.h"
#include"ds/SeqList.h"
#include"ds/LinkList.h"
#include"ds/LinkQueue.h"
#include"service/PartManager.h"
#include"service/OrderReserve_self.h"
using namespace std;

//功能：初始化单个拣货批次；参数：batch批次引用,batchId批次编号；返回：无
void InitPickBatch(PickBatch &batch,int batchId=1);
//功能：清空单个批次的清单数据；参数：batch批次引用；返回：无
void ClearPickBatch(PickBatch &batch);
//功能：销毁单个批次内部清单内存；参数：batch批次引用；返回：无
void DestroyPickBatch(PickBatch &batch);
//功能：销毁整组拣货批次（逐批释放后再释放外层顺序表）；参数：batches批次列表；返回：无
void DestroyAllPickBatches(SqList<PickBatch> &batches);

//功能：队首出队最多3张待拣单，用链表合并相同配件并保留分配明细，按货位排序；参数：om,pm,batchId批次号,outBatch输出批次；返回：生成成功true/队列空false
bool GenerateNextPickBatch(OrderManager &om,const PartManager &pm,int batchId,PickBatch &outBatch);
//功能：将待拣队列中全部领料单按每3单一批拆分为拣货清单；参数：om,pm,batches输出批次列表；返回：总批次数
int GenerateAllPickBatches(OrderManager &om,const PartManager &pm,SqList<PickBatch> &batches);
//功能：打印单个批次的合并拣货清单及各领料单分配明细；参数：batch批次常量引用；返回：无
void PrintPickBatch(const PickBatch &batch);
