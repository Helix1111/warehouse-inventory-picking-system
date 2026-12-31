//任务五：拣货路线规划、出库确认与策略对比（含选做全局最短巡回）
#pragma once
#include<string>
#include"ds/AMGraph.h"
#include"ds/SeqList.h"
#include"model/PickBatch.h"
#include"model/RoutePlan.h"
#include"service/LocationManager.h"
#include"service/PartManager.h"
using namespace std;

//仓库通道图与路线规划器
struct RoutePlanner{
    AMGraph graph; //仓库通道无向带权图
    string gate_id; //出库口节点编号（默认为"G00"）
};

//功能：初始化路线规划器与空图；参数：rp规划器,gateId出库口编号；返回：无
void InitRoutePlanner(RoutePlanner &rp,const string &gateId="G00");
//功能：清空图中全部顶点与边；参数：rp规划器；返回：无
void ClearRoutePlanner(RoutePlanner &rp);
//功能：初始化路线规划结果结构体；参数：res结果引用；返回：无
void InitRouteResult(RouteResult &res);
//功能：销毁路线结果内部顺序表内存；参数：res结果引用；返回：无
void DestroyRouteResult(RouteResult &res);

//功能：从nodes.csv与aisles.csv建立仓库通道带权无向图；参数：rp,nodesPath,aislesPath；返回：成功true/失败false
bool LoadGraphFromCSV(RoutePlanner &rp,const string &nodesPath,const string &aislesPath);
//功能：复用LocationManager已加载节点表与aisles.csv建图；参数：rp,lm,aislesPath；返回：成功true/失败false
bool LoadGraphWithNodes(RoutePlanner &rp,const LocationManager &lm,const string &aislesPath);

//功能：传统规则（按货位编号升序逐段Dijkstra+栈回溯求往返路线）；参数：rp,batch批次,outRes输出路线；返回：可达true/不可达false
bool PlanBatchRouteByOrder(const RoutePlanner &rp,const PickBatch &batch,RouteResult &outRes);
//功能：AI增强规则（每步就近选下一未访问货位，等距选货位号小者）；参数：rp,batch批次,outRes输出路线；返回：可达true/不可达false
bool PlanBatchRouteNearest(const RoutePlanner &rp,const PickBatch &batch,RouteResult &outRes);
//功能：选做扩展（Floyd全源最短路+Held-Karp状压DP求数学全局最短巡回路线）；参数：rp,batch批次,outRes输出路线；返回：可达true/不可达false
bool PlanBatchRouteOptimal(const RoutePlanner &rp,const PickBatch &batch,RouteResult &outRes);
//功能：对比传统顺序与AI就近策略在相同批次下的总距离与通道重复次数；参数：rp,batches,orderSummary,nearestSummary,printDetail；返回：无
void CompareStrategies(const RoutePlanner &rp,const SqList<PickBatch> &batches,StrategySummary &orderSummary,StrategySummary &nearestSummary,bool printDetail=false);
//功能：三策略同台对比（传统顺序/AI就近/全局最优）；参数：rp,batches,orderSummary,nearestSummary,optimalSummary,printDetail；返回：无
void CompareThreeStrategies(const RoutePlanner &rp,const SqList<PickBatch> &batches,StrategySummary &orderSummary,StrategySummary &nearestSummary,StrategySummary &optimalSummary,bool printDetail=false);

//功能：核对实拣数量与清单完全一致后确认出库并同步扣减账面与预占（防重复）；参数：pm,batch,actualQtys实拣数组,actualCount条数；返回：成功true/拒绝false
bool ConfirmBatchOutbound(PartManager &pm,PickBatch &batch,const int actualQtys[],int actualCount);
//功能：按清单足量拣货并确认出库；参数：pm,batch；返回：成功true/拒绝false
bool ConfirmBatchOutboundExact(PartManager &pm,PickBatch &batch);
//功能：打印单批完整行走路径、总距离与通道重复次数；参数：res路线结果；返回：无
void PrintRouteResult(const RouteResult &res);
