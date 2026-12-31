#include"service/OrderReserve_self.h"
#include<string>
#include<fstream>
#include<sstream>
using namespace std;

void InitOrderManager(OrderManager &om){
    InitList(om.orders);
    InitQueue(om.wait_queue);
}

void ClearOrderManager(OrderManager &om){
    ClearList(om.orders);
    string temp;
    while(DeQueue(om.wait_queue,temp)){}
}
void DestroyOrderManager(OrderManager &om){
    DestroyList(om.orders);
    DestroyQueue(om.wait_queue);
}

bool LoadOrderAndLines(OrderManager &om, const string &ordersPath, const string &linesPath){
    ifstream fOrders(ordersPath);
    ifstream fLine(linesPath);
    if (!fOrders.is_open()||!fLine.is_open())return false;
    ClearOrderManager(om);
    string line;

    if(!getline(fOrders,line))return false;
    while(getline(fOrders,line)){
        if (!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.empty()) continue;
        stringstream ss(line);
        OrderRecord rec;
        rec.item_count=0;
        rec.status=order_pending;
        if(!getline(ss,rec.base.order_id,','))continue;
        if(!getline(ss,rec.base.line_name,','))continue;
        ListPushBack(om.orders,rec);
    }

    if(!getline(fLine,line))return false;
    while(getline(fLine,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if (line.empty())continue;

        stringstream ss(line);
        lines item;
        if(!getline(ss,item.order_id,','))continue;
        if(!getline(ss,item.part_id,','))continue;
        if(!getline(ss,item.qty,','))continue;

        OrderRecord *rec=FindOrderById(om,item.order_id);
        if (rec!=nullptr&&rec->item_count<MAXSIZE){
            rec->items[rec->item_count++]=item;
        }
    }
    return true;
}

bool LoadEventsFromCSV(SqList<events> &eventList, const string &eventsPath){
    ifstream fin(eventsPath);
    if (!fin.is_open())return false;

    ClearList(eventList);
    string line;
    if(!getline(fin,line))return false;
    while(getline(fin,line)){
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        stringstream ss(line);
        events ev;
        if (!getline(ss,ev.event_id,',')) continue;
        if (!getline(ss,ev.action,',')) continue;
        if (!getline(ss,ev.order_id, ',')) continue;
        ListPushBack(eventList,ev);
    }
    return true;
}

OrderRecord *FindOrderById(OrderManager &om, const string &order_id){
    LNode<OrderRecord> *p=om.orders->next;
    while(p!=nullptr){
        if(p->data.base.order_id==order_id){
            return &(p->data);
        }
        p=p->next;
    }
    return nullptr;
}

//动态向领料单链表新增一条领料单记录（单号非空且不重复时插入，返回是否成功）
bool AddOrderRecord(OrderManager &om, const OrderRecord &rec){
    if(rec.base.order_id.empty()||rec.item_count<=0||rec.item_count>MAXSIZE) return false;
    if(FindOrderById(om,rec.base.order_id)!=nullptr) return false;
    OrderRecord copy=rec;
    copy.status=order_pending;
    ListPushBack(om.orders,copy);
    return true;
}

//从领料单链表动态删除指定单号（已出队拣货的单禁止删除；待拣单先释放预占并移出队列）
bool DeleteOrderById(OrderManager &om, PartManager &pm, const string &order_id){
    int pos=1;
    LNode<OrderRecord> *p=om.orders->next;
    while(p!=nullptr&&p->data.base.order_id!=order_id){
        p=p->next;
        pos++;
    }
    if(p==nullptr) return false;
    if(p->data.status==order_picked) return false;
    if(p->data.status==order_waiting){
        if(!CancelOrder(om,pm,order_id)) return false;
    }
    return ListDelete(om.orders,pos);
}
bool SubmitOrder(OrderManager &om, PartManager &pm, const string &order_id,SqList<ShortRecord> &shortages){
    ClearList(shortages);
    OrderRecord *rec = FindOrderById(om,order_id);
    if (rec==nullptr||rec->status!=order_pending||rec->item_count<=0) {
        return false;
    }
     string needPart[MAXSIZE];
    int needQty[MAXSIZE];
    int uniqueCount=0;

    for (int i=0;i<rec->item_count;i++) {
        int q = stoi(rec->items[i].qty);
        if (q <= 0) return false;

        int pos=-1;
        for (int j=0; j<uniqueCount;j++) {
            if (needPart[j]==rec->items[i].part_id) {
                pos=j;
                break;
            }
        }
        if (pos==-1) {
            needPart[uniqueCount] = rec->items[i].part_id;
            needQty[uniqueCount] = q;
            ++uniqueCount;
        } else {
            needQty[pos] += q;
        }
    }
    for (int i=0;i<uniqueCount;i++) {
        int idx=FindPartIndexById(pm,needPart[i]);
        if (idx==-1) {
            ListPushBack(shortages,ShortRecord{needPart[i],needQty[i]});
        } else if (pm.avaliable_stock[idx]<needQty[i]) {
            ListPushBack(shortages,ShortRecord{needPart[i],needQty[i]-pm.avaliable_stock[idx]});
        }
    }
     if (shortages.length>0) {
        rec->status=order_rejected;
        return false;
    }
    for (int i=0;i<uniqueCount;i++) {
        ReserveStock(pm,needPart[i],needQty[i]);
    }
    rec->status=order_waiting;
    EnQueue(om.wait_queue, rec->base.order_id);
    return true;
}
bool CancelOrder(OrderManager &om, PartManager &pm, const string &order_id){
    OrderRecord *rec=FindOrderById(om,order_id);
    if(rec==nullptr||rec->status!=order_waiting)return false;
    string removedId;
    bool removed=RemoveFromQueue(om.wait_queue,[&order_id](const string &id){return id==order_id;}
,removedId);
    if(!removed)return false;
    for(int i=0;i<rec->item_count;i++){
        int q=stoi(rec->items[i].qty);
        ReleaseReservedStock(pm,rec->items[i].part_id,q);
    }
    rec->status=order_cancelled;
    return true;
}

void SubmitAllOrders(OrderManager &om, PartManager &pm){
    SqList<ShortRecord>shortages;
    InitList(shortages);
    LNode<OrderRecord> *p=om.orders->next;
    while(p!=nullptr){
        SubmitOrder(om,pm,p->data.base.order_id,shortages);
        p=p->next;
    }
    DestroyList(shortages);
}
void ApplyCancelEvents(OrderManager &om, PartManager &pm, const SqList<events> &eventList) {
    for (int i=0;i<eventList.length;i++) {
        if (eventList.elem[i].action=="取消") {
            CancelOrder(om,pm,eventList.elem[i].order_id);
        }
    }
}