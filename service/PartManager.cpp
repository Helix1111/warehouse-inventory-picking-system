//任务一

#include"service/PartManager.h"
#include"ds/Search.h"
#include<fstream>
#include<sstream>
using namespace std;

static void ExpandStockArrays(PartManager &pm) {
    int new_capacity = pm.stock_capacity * 2;
    int *new_book = new int[new_capacity];
    int *new_reserved = new int[new_capacity];
    int *new_avail = new int[new_capacity];
    for (int i = 0; i < pm.parts.length; ++i) {
        new_book[i] = pm.book_stock[i];
        new_reserved[i] = pm.reserved_stock[i];
        new_avail[i] = pm.avaliable_stock[i];
    }
    delete[] pm.book_stock;
    delete[] pm.reserved_stock;
    delete[] pm.avaliable_stock;
    pm.book_stock = new_book;
    pm.reserved_stock = new_reserved;
    pm.avaliable_stock = new_avail;
    pm.stock_capacity = new_capacity;
}//扩容库存数组

void InitPartManager(PartManager &pm, int initCap){
    int cap=initCap>16?initCap:32;
    InitList(pm.parts, cap);
    pm.stock_capacity = cap;
    pm.book_stock = new int[cap];
    pm.reserved_stock = new int[cap];
    pm.avaliable_stock = new int[cap];
}

void DestroyPartManager(PartManager &pm){
   DestroyList(pm.parts);
   delete[] pm.book_stock;
    delete[] pm.reserved_stock;
    delete[] pm.avaliable_stock;
    pm.book_stock = nullptr;
    pm.reserved_stock = nullptr;
    pm.avaliable_stock = nullptr;
    pm.stock_capacity = 0;
}

void ClearPart(PartManager &pm){
    ClearList(pm.parts);
}

static string TrimPartCsvField(string s){
    if(s.size()>=3&&(unsigned char)s[0]==0xEF&&(unsigned char)s[1]==0xBB&&(unsigned char)s[2]==0xBF){
        s.erase(0,3);
    }
    size_t l=0,r=s.size();
    while(l<r&&(s[l]==' '||s[l]=='\t'||s[l]=='\r'||s[l]=='\n')) l++;
    while(r>l&&(s[r-1]==' '||s[r-1]=='\t'||s[r-1]=='\r'||s[r-1]=='\n')) r--;
    return s.substr(l,r-l);
}

bool LoadPartsFromCSV(PartManager &pm, const string &filepath){
    ifstream fin(filepath);
    if (!fin.is_open()) {return false;}//打不开

    ClearPart(pm);
    string line;

    if (!getline(fin,line)) {return false;}//文件为空

    while(getline(fin,line)){
        if(!line.empty()&&line.back()=='\r'){line.pop_back();}
        if(line.empty()){continue;}
        stringstream ss(line);
        Part p;
        if(!getline(ss,p.part_id,',')){continue;}  //读取配件编码
        if(!getline(ss,p.name,',')){continue;}  //读取配件名
        if(!getline(ss,p.spec,',')){continue;}  //读取规格
        if(!getline(ss,p.location_id,',')){continue;}  //读取固定货位编号
        if(!getline(ss,p.stock,',')){continue;}  //读取期初库存
        p.part_id=TrimPartCsvField(p.part_id);
        p.name=TrimPartCsvField(p.name);
        p.spec=TrimPartCsvField(p.spec);
        p.location_id=TrimPartCsvField(p.location_id);
        p.stock=TrimPartCsvField(p.stock);

        try {
            int initQty = stoi(p.stock);
            AddPart(pm, p, initQty);
        } catch (...) {
            continue;
        }

    }
    return true;
}

int FindPartIndexById(const PartManager &pm, const string &part_id){
    return Search_Seq(pm.parts, part_id, [](const Part &p) -> const string & {
        return p.part_id;
    });
}

int FindPartIndexByName(const PartManager &pm, const string &name){
    return Search_Seq(pm.parts, name, [](const Part &p) -> const string & {
        return p.name;
    });
}

bool AddPart(PartManager &pm, const Part &part, int initialStock){
    if (part.part_id.empty() || part.name.empty() || part.spec.empty() || part.location_id.empty() || initialStock < 0) {
        return false; 
    }  //字段为空或库存为负

    if (FindPartIndexById(pm, part.part_id) != -1) {
        return false; //编码已存在
    }

    int index=pm.parts.length;

    if (index>=pm.stock_capacity) {
        ExpandStockArrays(pm);
    }
    ListPushBack(pm.parts, part);
    pm.book_stock[index] = initialStock;
    pm.reserved_stock[index] = 0;
    pm.avaliable_stock[index] = initialStock;
    return true;
}

bool DeletePart(PartManager &pm, const string &part_id){
    int index = FindPartIndexById(pm, part_id);
    if (index==-1||pm.reserved_stock[index]>0){return false;}//找不到

    int oldlen=pm.parts.length;
    if(!ListDelete(pm.parts,index+1)){return false;}//删除配件信息

    for (int i=index+1;i<oldlen;i++){
        pm.book_stock[i-1]=pm.book_stock[i];
        pm.reserved_stock[i-1]=pm.reserved_stock[i];
        pm.avaliable_stock[i-1]=pm.avaliable_stock[i];
    }
    return true;
}

bool UpdatePart(PartManager &pm, const Part &part){
    int index = FindPartIndexById(pm, part.part_id);
    if (index==-1){return false;}//找不到

    pm.parts.elem[index].name = part.name;
    pm.parts.elem[index].spec = part.spec;
    pm.parts.elem[index].location_id = part.location_id;
    return true;
}

bool QueryPartStock(const PartManager &pm, const string &partId,Part &outPart, int &book, int &reserved, int &avail){
    int index= FindPartIndexById(pm, partId);
    if (index==-1){return false;}//找不到

    outPart = pm.parts.elem[index];
    book = pm.book_stock[index];
    reserved = pm.reserved_stock[index];
    avail = pm.avaliable_stock[index];
    return true;
}

bool StockIn(PartManager &pm, const string &partId, int qty){
    if (qty <= 0) {return false;} //入库数量必须大于0
    int index= FindPartIndexById(pm, partId);
    if (index==-1){return false;}//找不到
    pm.book_stock[index] += qty;
    pm.avaliable_stock[index]=pm.book_stock[index]-pm.reserved_stock[index];
    return true;
}

bool ReserveStock(PartManager &pm, const string &partId, int qty){
    if (qty <= 0) {return false;} //预占数量必须大于0
    int index= FindPartIndexById(pm, partId);
    if (index==-1){return false;}//找不到
    if (pm.avaliable_stock[index] < qty) {return false;} //可用库存不足
    pm.reserved_stock[index] += qty;
    pm.avaliable_stock[index]=pm.book_stock[index]-pm.reserved_stock[index];
    return true;
}

bool ReleaseReservedStock(PartManager &pm, const string &partId, int qty){
    if (qty <= 0) {return false;} //释放数量必须大于0
    int index= FindPartIndexById(pm, partId);
    if (index==-1){return false;}//找不到
    if (pm.reserved_stock[index] < qty) {return false;} //预占库存不足
    pm.reserved_stock[index] -= qty;
    pm.avaliable_stock[index]=pm.book_stock[index]-pm.reserved_stock[index];
    return true;
}

bool ConfirmOutbound(PartManager &pm, int index, int qty) {
    if (index < 0 || index >= pm.parts.length || qty <= 0 ||
        pm.book_stock[index] < qty || pm.reserved_stock[index] < qty) {
        return false;
    }
    pm.book_stock[index] -= qty;
    pm.reserved_stock[index] -= qty;
    pm.avaliable_stock[index] = pm.book_stock[index] - pm.reserved_stock[index];
    return true;
}