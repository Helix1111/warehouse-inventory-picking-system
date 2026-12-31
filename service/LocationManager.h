//任务二：仓库货位管理与配件检索
#pragma once
#include<string>
#include"ds/LocationTree.h"
#include"model/LocationNode.h"
#include"ds/SeqList.h"
#include"service/PartManager.h"
using namespace std;

//货位与节点管理结构体（层次树用于库区/货架遍历，顺序表保存全部节点信息）
struct LocationManager{
    LocationTree tree; //仓库货位层次多叉树（根->库区->货架->货位）
    SqList<LocationNode> nodes; //全部通道节点顺序表（出库口、路口、货位）
};

//功能：初始化货位树与节点表；参数：lm货位管理器；返回：无
void InitLocationManager(LocationManager &lm);
//功能：销毁货位树与节点表并释放内存；参数：lm货位管理器；返回：无
void DestroyLocationManager(LocationManager &lm);
//功能：清空并重置货位树与节点表；参数：lm货位管理器；返回：无
void ClearLocationManager(LocationManager &lm);

//功能：从nodes.csv载入全部节点并将货位建入层次树；参数：lm管理器,filepath文件路径；返回：成功true/失败false
bool LoadLocationsFromCSV(LocationManager &lm,const string &filepath);
//功能：按节点编号顺序查找下标；参数：lm管理器,node_id节点编号；返回：0-based下标，未找到返回-1
int FindLocationIndexById(const LocationManager &lm,const string &node_id);
//功能：遍历指定库区下全部货位及配件并按货位排序；参数：lm货位管理器,pm配件管理器,zone库区名,outList输出列表；返回：库区存在且非空返回true
bool QueryByZone(const LocationManager &lm, const PartManager &pm,const string &zone, SqList<LocationView> &outList);
//功能：遍历指定货架下全部货位及配件并按货位排序；参数：lm货位管理器,pm配件管理器,rack_id货架号,outList输出列表；返回：货架存在返回true
bool QueryByRack(const LocationManager &lm, const PartManager &pm,const string &rack_id, SqList<LocationView> &outList);
//功能：按名称或规格关键词(KMP匹配)检索货位并按货位排序；参数：lm,pm,keyword关键词,outList输出列表,zoneFilter可选库区过滤；返回：无
void SearchByKeyword(const LocationManager &lm, const PartManager &pm,const string &keyword, SqList<LocationView> &outList,const string &zoneFilter = "");
