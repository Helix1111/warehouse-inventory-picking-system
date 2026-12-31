//任务四：领料单合并与拣货清单生成
#include"service/PickMerge.h"
#include"ds/Sort.h"
#include<iostream>
using namespace std;

//在合并链表中按配件编码查找已有节点，找不到返回nullptr
static LNode<PickItem> *FindPickNodeByPartId(LinkList<PickItem> mergeList,const string &part_id){
    LNode<PickItem> *p=mergeList->next;
    while(p!=nullptr){
        if(p->data.part_id==part_id) return p;
        p=p->next;
    }
    return nullptr;
}

//向指定拣货项追加（或累加）某张领料单的分配明细
static void AddOrderAllocation(PickItem &item,const string &order_id,int qty){
    for(int i=0;i<item.alloc_count;i++){
        if(item.allocs[i].order_id==order_id){
            item.allocs[i].qty+=qty;
            return;
        }
    }
    if(item.alloc_count<MAX_BATCH_ORDERS){
        item.allocs[item.alloc_count].order_id=order_id;
        item.allocs[item.alloc_count].qty=qty;
        item.alloc_count++;
    }
}

void InitPickBatch(PickBatch &batch,int batchId){
    batch.batch_id=batchId;
    batch.order_count=0;
    batch.total_pieces=0;
    batch.confirmed=false;
    InitList(batch.items);
}

void ClearPickBatch(PickBatch &batch){
    batch.order_count=0;
    batch.total_pieces=0;
    batch.confirmed=false;
    ClearList(batch.items);
}

void DestroyPickBatch(PickBatch &batch){
    batch.order_count=0;
    batch.total_pieces=0;
    batch.confirmed=false;
    DestroyList(batch.items);
}

void DestroyAllPickBatches(SqList<PickBatch> &batches){
    for(int i=0;i<batches.length;i++){
        DestroyPickBatch(batches.elem[i]);
    }
    DestroyList(batches);
}

//从待拣队列队首取出最多3张领料单合并，按货位编号升序生成拣货清单
bool GenerateNextPickBatch(OrderManager &om,const PartManager &pm,int batchId,PickBatch &outBatch){
    ClearPickBatch(outBatch);
    outBatch.batch_id=batchId;

    //1.从待拣队列FIFO取出最多3张有效领料单
    OrderRecord *pickedOrders[MAX_BATCH_ORDERS];
    int pickedCount=0;
    while(pickedCount<MAX_BATCH_ORDERS&&!QueueEmpty(om.wait_queue)){
        string oid;
        if(!DeQueue(om.wait_queue,oid)) break;
        OrderRecord *rec=FindOrderById(om,oid);
        if(rec==nullptr||rec->status!=order_waiting) continue;
        rec->status=order_picked;
        outBatch.order_ids[pickedCount]=oid;
        pickedOrders[pickedCount]=rec;
        pickedCount++;
    }
    if(pickedCount==0) return false;
    outBatch.order_count=pickedCount;

    //2.用单链表汇总相同配件数量，同时保留各领料单分配明细
    LinkList<PickItem> mergeList;
    InitList(mergeList);
    for(int i=0;i<pickedCount;i++){
        OrderRecord *rec=pickedOrders[i];
        const string &oid=rec->base.order_id;
        for(int j=0;j<rec->item_count;j++){
            const string &pid=rec->items[j].part_id;
            int qty=0;
            try{
                qty=stoi(rec->items[j].qty);
            }catch(...){
                continue;
            }
            if(qty<=0) continue;

            LNode<PickItem> *node=FindPickNodeByPartId(mergeList,pid);
            if(node==nullptr){
                PickItem item;
                item.part_id=pid;
                item.location_id="";
                item.part_name="";
                int partIdx=FindPartIndexById(pm,pid);
                if(partIdx!=-1){
                    item.location_id=pm.parts.elem[partIdx].location_id;
                    item.part_name=pm.parts.elem[partIdx].name;
                }
                item.total_qty=qty;
                item.alloc_count=0;
                AddOrderAllocation(item,oid,qty);
                ListPushBack(mergeList,item);
            }else{
                node->data.total_qty+=qty;
                AddOrderAllocation(node->data,oid,qty);
            }
        }
    }

    //3.将合并链表导出至批次清单，统计总件数并销毁临时链表
    LNode<PickItem> *p=mergeList->next;
    while(p!=nullptr){
        ListPushBack(outBatch.items,p->data);
        outBatch.total_pieces+=p->data.total_qty;
        p=p->next;
    }
    DestroyList(mergeList);

    //4.调用快速排序，按货位编号升序排列拣货清单
    QuickSort(outBatch.items.elem,outBatch.items.length,[](const PickItem &a,const PickItem &b){
        if(a.location_id!=b.location_id) return a.location_id<b.location_id;
        return a.part_id<b.part_id;
    });
    outBatch.confirmed=false;
    return true;
}

//将当前待拣队列全部领料单按每3单一批依次生成拣货清单
int GenerateAllPickBatches(OrderManager &om,const PartManager &pm,SqList<PickBatch> &batches){
    for(int i=0;i<batches.length;i++){
        DestroyPickBatch(batches.elem[i]);
    }
    ClearList(batches);

    int nextBatchId=1;
    while(!QueueEmpty(om.wait_queue)){
        PickBatch batch;
        InitPickBatch(batch,nextBatchId);
        if(GenerateNextPickBatch(om,pm,nextBatchId,batch)){
            ListPushBack(batches,batch);
            nextBatchId++;
        }else{
            DestroyPickBatch(batch);
            break;
        }
    }
    return batches.length;
}

//打印单个拣货批次的拣货清单和逐单分配明细
void PrintPickBatch(const PickBatch &batch){
    cout<<"=== 拣货批次 #"<<batch.batch_id<<" (包含领料单: ";
    for(int i=0;i<batch.order_count;i++){
        if(i>0) cout<<", ";
        cout<<batch.order_ids[i];
    }
    cout<<" | 共 "<<batch.total_pieces<<" 件 | 状态: "<<(batch.confirmed?"已确认出库":"待拣/未出库")<<") ==="<<endl;

    for(int i=0;i<batch.items.length;i++){
        const PickItem &it=batch.items.elem[i];
        cout<<"  货位="<<it.location_id<<"  配件="<<it.part_id<<"("<<it.part_name<<")  总拣="<<it.total_qty<<"件  分配明细=[";
        for(int j=0;j<it.alloc_count;j++){
            if(j>0) cout<<", ";
            cout<<it.allocs[j].order_id<<":"<<it.allocs[j].qty;
        }
        cout<<"]"<<endl;
    }
}
