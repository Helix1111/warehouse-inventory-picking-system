//任务一：配件信息与库存管理
#pragma once
#include "model/Part.h"
#include<string>
#include "ds/SeqList.h"
using namespace std;

//配件与库存管理结构体（顺序表存档案，三个平行数组同步维护库存）
struct PartManager{
    SqList<Part> parts;  //配件信息（使用顺序表）
    int stock_capacity;  //库存数组当前最大容量
    int *book_stock;  //账面库存数组
    int *reserved_stock;  //预占库存数组
    int *avaliable_stock;  //可用库存数组（=账面库存-预占库存）
};

//功能：初始化配件管理器与库存数组；参数：pm管理器,initCap初始容量；返回：无
void InitPartManager(PartManager &pm, int initCap = 32);
//功能：销毁配件顺序表与库存数组并释放内存；参数：pm管理器；返回：无
void DestroyPartManager(PartManager &pm);
//功能：清空配件记录（保留底层容量）；参数：pm管理器；返回：无
void ClearPart(PartManager &pm);

//功能：从items.csv加载配件档案与期初库存；参数：pm管理器,filepath文件路径；返回：成功true/失败false
bool LoadPartsFromCSV(PartManager &pm, const string &filepath);

//功能：按配件编码顺序查找下标；参数：pm管理器,part_id配件编码；返回：0-based下标，未找到返回-1
int FindPartIndexById(const PartManager &pm, const string &part_id);
//功能：按配件名称顺序查找下标；参数：pm管理器,name配件名；返回：0-based下标，未找到返回-1
int FindPartIndexByName(const PartManager &pm, const string &name);

//功能：新增配件及期初库存；参数：pm管理器,part配件档案,initialStock期初库存；返回：成功true/失败false
bool AddPart(PartManager &pm, const Part &part, int initialStock);
//功能：删除指定编码配件并同步左移库存数组；参数：pm管理器,part_id配件编码；返回：成功true/失败false
bool DeletePart(PartManager &pm, const string &part_id);
//功能：按编码更新配件名称、规格与货位；参数：pm管理器,part新档案；返回：成功true/失败false
bool UpdatePart(PartManager &pm, const Part &part);
//功能：按编码查询配件档案及三项库存；参数：pm管理器,partId编码,outPart/book/reserved/avail输出参数；返回：找到true/否则false
bool QueryPartStock(const PartManager &pm, const string &partId,Part &outPart, int &book, int &reserved, int &avail);

//功能：登记配件入库并重算可用库存；参数：pm管理器,partId编码,qty入库数量(>0)；返回：成功true/失败false
bool StockIn(PartManager &pm, const string &partId, int qty);

//功能：增加指定配件预占并重算可用库存；参数：pm管理器,partId编码,qty预占数量；返回：成功true/失败false
bool ReserveStock(PartManager &pm, const string &partId, int qty);
//功能：释放指定配件预占并重算可用库存；参数：pm管理器,partId编码,qty释放数量；返回：成功true/失败false
bool ReleaseReservedStock(PartManager &pm, const string &partId, int qty);
//功能：出库确认时按数组下标同步扣减账面与预占；参数：pm管理器,index配件下标,qty扣减数量；返回：成功true/失败false
bool ConfirmOutbound(PartManager &pm,int index,int qty);
