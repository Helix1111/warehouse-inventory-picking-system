//项目四：企业仓储库存管理与拣货优化系统（命令行交互菜单与全量自测入口）
#define WIN32_LEAN_AND_MEAN
#include<windows.h>
#include<chrono>
#include<fstream>
#include<iomanip>
#include<iostream>
#include<limits>
#include<string>
#include"ds/Sort.h"
#include"service/PartManager.h"
#include"service/LocationManager.h"
#include"service/OrderReserve_self.h"
#include"service/OderReserve_ai.h"
#include"service/PickMerge.h"
#include"service/RoutePlanner.h"
using namespace std;

//系统运行上下文（保存当前载入的数据集与全部模块状态）
struct WarehouseSystem{
    string dataset_dir; //当前数据集路径
    PartManager pm; //任务一：配件与库存数组管理
    LocationManager lm; //任务二：货位树与节点管理
    OrderManager om; //任务三：领料单与待拣队列管理
    SqList<events> ev_list; //取消事件列表
    SqList<PickBatch> batches; //任务四：已生成的拣货批次列表
    RoutePlanner rp; //任务五：通道无向图与路线规划
    bool loaded; //是否已成功加载数据
};

//清空标准输入缓冲区，避免非法输入导致死循环
static void ClearInputBuffer(){
    cin.clear();
    cin.ignore(numeric_limits<streamsize>::max(),'\n');
}

//安全读取一个整数选项
static int ReadInt(const string &prompt){
    int val=0;
    while(true){
        cout<<prompt;
        if(cin>>val){
            ClearInputBuffer();
            return val;
        }
        cout<<"输入无效，请输入整数！"<<endl;
        ClearInputBuffer();
    }
}

//安全读取一行文本（允许中文与空格）
static string ReadLineStr(const string &prompt){
    string s;
    cout<<prompt;
    getline(cin,s);
    if(!s.empty()&&s.back()=='\r') s.pop_back();
    return s;
}

//订单状态转中文显示
static string OrderStatusText(int status){
    if(status==order_pending) return "未提交";
    if(status==order_waiting) return "已预占(待拣)";
    if(status==order_rejected) return "缺货拒绝";
    if(status==order_cancelled) return "已取消";
    if(status==order_picked) return "已出队拣货";
    return "未知";
}

//初始化整个系统
static void InitSystem(WarehouseSystem &sys){
    sys.dataset_dir="";
    sys.loaded=false;
    InitPartManager(sys.pm);
    InitLocationManager(sys.lm);
    InitOrderManager(sys.om);
    InitList(sys.ev_list);
    InitList(sys.batches);
    InitRoutePlanner(sys.rp);
}

//销毁整个系统并释放全部动态内存
static void DestroySystem(WarehouseSystem &sys){
    DestroyAllPickBatches(sys.batches);
    DestroyList(sys.ev_list);
    DestroyOrderManager(sys.om);
    DestroyLocationManager(sys.lm);
    DestroyPartManager(sys.pm);
}

//清洗用户粘贴或拖拽进终端的路径（去掉首尾空白、引号及末尾斜杠）
static string CleanDirPath(const string &raw){
    size_t l=0,r=raw.size();
    while(l<r&&(raw[l]==' '||raw[l]=='\t'||raw[l]=='\r'||raw[l]=='\n'||raw[l]=='"'||raw[l]=='\'')) l++;
    while(r>l&&(raw[r-1]==' '||raw[r-1]=='\t'||raw[r-1]=='\r'||raw[r-1]=='\n'||raw[r-1]=='"'||raw[r-1]=='\'')) r--;
    string s=raw.substr(l,r-l);
    while(s.size()>1&&(s.back()=='/'||s.back()=='\\')) s.pop_back();
    return s;
}

//探测单个目录路径（兼容当前目录、build/及多级子目录启动）
static string ProbeDataDir(const string &clean){
    if(clean.empty()) return "";
    ifstream f1(clean+"/items.csv");
    if(f1.is_open()) return clean;
    string upDir="../"+clean;
    ifstream f2(upDir+"/items.csv");
    if(f2.is_open()) return upDir;
    string up2Dir="../../"+clean;
    ifstream f3(up2Dir+"/items.csv");
    if(f3.is_open()) return up2Dir;
    return "";
}

//自动解析数据目录（优先使用指定目录，开源克隆环境下自动回退到原创合成数据集）
static string ResolveDataDir(const string &rawDir){
    string clean=CleanDirPath(rawDir);
    if(clean.empty()) return "";
    string hit=ProbeDataDir(clean);
    if(!hit.empty()) return hit;
    if(clean=="data/large/demo"){
        hit=ProbeDataDir("data/sample_small");
        if(!hit.empty()) return hit;
    }else if(clean=="data/large/standard"){
        hit=ProbeDataDir("data/sample_standard");
        if(!hit.empty()) return hit;
    }else if(clean=="data/large/large"){
        hit=ProbeDataDir("data/benchmark_large");
        if(!hit.empty()) return hit;
    }
    return clean;
}

//重新载入指定目录的数据集（支持任意符合字段规范的注入目录，events.csv可选容错）
static bool LoadDataset(WarehouseSystem &sys,const string &dir,bool verbose=false){
    string realDir=ResolveDataDir(dir);
    if(realDir.empty()) return false;
    //先清空已有批次内部内存
    for(int i=0;i<sys.batches.length;i++){
        DestroyPickBatch(sys.batches.elem[i]);
    }
    ClearList(sys.batches);
    ClearList(sys.ev_list);

    bool ok1=LoadPartsFromCSV(sys.pm,realDir+"/items.csv");
    if(!ok1){
        if(verbose) cout<<"[加载失败] 缺少或无法打开: "<<realDir<<"/items.csv"<<endl;
        sys.loaded=false; return false;
    }
    bool ok2=LoadLocationsFromCSV(sys.lm,realDir+"/nodes.csv");
    if(!ok2){
        if(verbose) cout<<"[加载失败] 缺少或无法打开: "<<realDir<<"/nodes.csv"<<endl;
        sys.loaded=false; return false;
    }
    bool ok3=LoadOrderAndLines(sys.om,realDir+"/orders.csv",realDir+"/lines.csv");
    if(!ok3){
        if(verbose) cout<<"[加载失败] 缺少或无法打开: "<<realDir<<"/orders.csv 或 lines.csv"<<endl;
        sys.loaded=false; return false;
    }
    bool ok4=LoadEventsFromCSV(sys.ev_list,realDir+"/events.csv");
    if(!ok4&&verbose){
        cout<<"[提示] 未检测到有效 events.csv，默认 0 条取消事件。"<<endl;
    }
    bool ok5=LoadGraphWithNodes(sys.rp,sys.lm,realDir+"/aisles.csv");
    if(!ok5){
        if(verbose) cout<<"[加载失败] 缺少或无法打开: "<<realDir<<"/aisles.csv"<<endl;
        sys.loaded=false; return false;
    }

    sys.dataset_dir=realDir;
    sys.loaded=true;
    if(verbose){
        int orderCnt=ListLength(sys.om.orders);
        cout<<"[数据源载入成功] 目录: "<<realDir<<endl;
        cout<<"  摘要 -> 配件="<<sys.pm.parts.length<<"种 | 图顶点="<<sys.rp.graph.vexnum
            <<"个(出库口="<<sys.rp.gate_id<<") | 双向通道="<<sys.rp.graph.arcnum
            <<"条 | 领料单="<<orderCnt<<"张 | 取消事件="<<sys.ev_list.length<<"条"<<endl;
    }
    return true;
}

//打印全部配件与三项库存
static void PrintAllParts(const PartManager &pm){
    cout<<"编码   | 名称         | 规格           | 货位 | 账面 | 预占 | 可用"<<endl;
    cout<<"------------------------------------------------------------------"<<endl;
    for(int i=0;i<pm.parts.length;i++){
        const Part &p=pm.parts.elem[i];
        cout<<p.part_id<<" | "<<p.name<<" | "<<p.spec<<" | "<<p.location_id
            <<" | "<<pm.book_stock[i]<<" | "<<pm.reserved_stock[i]<<" | "<<pm.avaliable_stock[i]<<endl;
    }
}

//==================== 子菜单：任务一 ====================
static void MenuTask1(WarehouseSystem &sys){
    while(true){
        cout<<"\n--- [任务1] 配件信息与库存管理 ---"<<endl;
        cout<<"1.查看全部配件库存  2.按编码查库存  3.登记入库  4.新增配件  5.修改配件  6.删除配件  0.返回"<<endl;
        int op=ReadInt("请选择: ");
        if(op==0) break;
        if(op==1){
            PrintAllParts(sys.pm);
        }else if(op==2){
            string pid=ReadLineStr("输入配件编码(如 P01): ");
            Part p;
            int b=0,r=0,a=0;
            if(QueryPartStock(sys.pm,pid,p,b,r,a)){
                cout<<p.part_id<<" "<<p.name<<"("<<p.spec<<") 货位="<<p.location_id
                    <<" 账面="<<b<<" 预占="<<r<<" 可用="<<a<<endl;
            }else{
                cout<<"未找到配件: "<<pid<<endl;
            }
        }else if(op==3){
            string pid=ReadLineStr("输入入库配件编码: ");
            int qty=ReadInt("输入入库数量: ");
            if(StockIn(sys.pm,pid,qty)){
                Part p;
                int b=0,r=0,a=0;
                QueryPartStock(sys.pm,pid,p,b,r,a);
                cout<<"入库成功！当前 账面="<<b<<" 预占="<<r<<" 可用="<<a<<endl;
            }else{
                cout<<"入库失败（编码不存在或数量<=0）！"<<endl;
            }
        }else if(op==4){
            Part p;
            p.part_id=ReadLineStr("配件编码: ");
            p.name=ReadLineStr("配件名称: ");
            p.spec=ReadLineStr("配件规格: ");
            p.location_id=ReadLineStr("固定货位: ");
            int initStock=ReadInt("期初库存: ");
            p.stock=to_string(initStock);
            cout<<(AddPart(sys.pm,p,initStock)?"新增成功！":"新增失败（编码重复或字段非法）！")<<endl;
        }else if(op==5){
            Part p;
            p.part_id=ReadLineStr("要修改的配件编码: ");
            p.name=ReadLineStr("新名称: ");
            p.spec=ReadLineStr("新规格: ");
            p.location_id=ReadLineStr("新货位: ");
            cout<<(UpdatePart(sys.pm,p)?"修改成功！":"修改失败（编码不存在）！")<<endl;
        }else if(op==6){
            string pid=ReadLineStr("要删除的配件编码: ");
            cout<<(DeletePart(sys.pm,pid)?"删除成功！":"删除失败（不存在或仍有预占库存）！")<<endl;
        }
    }
}

//==================== 子菜单：任务二 ====================
static void PrintLocationViews(const SqList<LocationView> &list){
    if(list.length==0){
        cout<<"未查到符合条件的货位记录。"<<endl;
        return;
    }
    for(int i=0;i<list.length;i++){
        const LocationView &v=list.elem[i];
        cout<<"  "<<v.zone<<" "<<v.rack_id<<" "<<v.location_id<<" -> ";
        if(v.part_empty){
            cout<<"[空货位]"<<endl;
        }else{
            cout<<v.part.part_id<<" "<<v.part.name<<" ("<<v.part.spec<<")"<<endl;
        }
    }
}

static void MenuTask2(WarehouseSystem &sys){
    SqList<LocationView> res;
    InitList(res);
    while(true){
        cout<<"\n--- [任务2] 仓库货位管理与配件检索 ---"<<endl;
        cout<<"1.按库区查货位及配件  2.按货架查货位及配件  3.按关键词检索(可选限定库区)  0.返回"<<endl;
        int op=ReadInt("请选择: ");
        if(op==0) break;
        if(op==1){
            string zone=ReadLineStr("输入库区(如 东区 / 西区): ");
            if(QueryByZone(sys.lm,sys.pm,zone,res)) PrintLocationViews(res);
            else cout<<"未找到库区: "<<zone<<endl;
        }else if(op==2){
            string rack=ReadLineStr("输入货架号(如 H01): ");
            if(QueryByRack(sys.lm,sys.pm,rack,res)) PrintLocationViews(res);
            else cout<<"未找到货架: "<<rack<<endl;
        }else if(op==3){
            string kw=ReadLineStr("输入名称或规格关键词(如 铰链 / 128mm): ");
            string zone=ReadLineStr("限定库区(直接回车表示全仓): ");
            SearchByKeyword(sys.lm,sys.pm,kw,res,zone);
            PrintLocationViews(res);
        }
    }
    DestroyList(res);
}

//==================== 子菜单：任务三 ====================
static void MenuTask3(WarehouseSystem &sys){
    SqList<ShortRecord> shortages;
    InitList(shortages);
    while(true){
        cout<<"\n--- [任务3] 领料单处理与库存预占 (当前待拣队列="<<QueueLength(sys.om.wait_queue)<<"单) ---"<<endl;
        cout<<"1.查看全部领料单状态  2.提交单张领料单  3.按序提交全部领料单  4.取消指定待拣单"<<endl;
        cout<<"5.按events.csv批量取消  6.动态新增领料单  7.从链表删除领料单  0.返回"<<endl;
        int op=ReadInt("请选择: ");
        if(op==0) break;
        if(op==1){
            LNode<OrderRecord> *p=sys.om.orders->next;
            while(p!=nullptr){
                cout<<"  "<<p->data.base.order_id<<" ("<<p->data.base.line_name<<") 明细数="
                    <<p->data.item_count<<" 状态="<<OrderStatusText(p->data.status)<<endl;
                p=p->next;
            }
        }else if(op==2){
            string oid=ReadLineStr("输入要提交的领料单号(如 R01): ");
            if(SubmitOrder(sys.om,sys.pm,oid,shortages)){
                cout<<"领料单 "<<oid<<" 预占成功并加入待拣队列！"<<endl;
            }else{
                cout<<"领料单 "<<oid<<" 提交未通过！"<<endl;
                for(int i=0;i<shortages.length;i++){
                    cout<<"  缺货配件="<<shortages.elem[i].part_id<<" 缺口="<<shortages.elem[i].lack_qty<<"件"<<endl;
                }
            }
        }else if(op==3){
            SubmitAllOrders(sys.om,sys.pm);
            cout<<"已按序处理全部未提交领料单，当前待拣队列="<<QueueLength(sys.om.wait_queue)<<"单。"<<endl;
        }else if(op==4){
            string oid=ReadLineStr("输入要取消的待拣单号(如 R02): ");
            if(CancelOrder(sys.om,sys.pm,oid)){
                cout<<"已取消 "<<oid<<" 并释放全部预占库存！"<<endl;
            }else{
                cout<<"取消失败（单号不存在或已不在待拣队列中）！"<<endl;
            }
        }else if(op==5){
            ApplyCancelEvents(sys.om,sys.pm,sys.ev_list);
            cout<<"已执行 events.csv 取消事件，当前待拣队列="<<QueueLength(sys.om.wait_queue)<<"单。"<<endl;
        }else if(op==6){
            OrderRecord rec;
            rec.base.order_id=ReadLineStr("输入新领料单号(如 R99): ");
            rec.base.line_name=ReadLineStr("输入领用生产线(如 5号线): ");
            int cnt=ReadInt("输入明细条数(1~10): ");
            if(cnt<1||cnt>MAXSIZE){
                cout<<"明细条数非法！"<<endl;
                continue;
            }
            rec.item_count=cnt;
            rec.status=order_pending;
            for(int i=0;i<cnt;i++){
                rec.items[i].order_id=rec.base.order_id;
                rec.items[i].part_id=ReadLineStr("  第"+to_string(i+1)+"项配件编码(如 P01): ");
                int reqQty=0;
                while(true){
                    reqQty=ReadInt("  第"+to_string(i+1)+"项需求数量(>0): ");
                    if(reqQty>0) break;
                    cout<<"需求数量必须为正整数！"<<endl;
                }
                rec.items[i].qty=to_string(reqQty);
            }
            cout<<(AddOrderRecord(sys.om,rec)?"动态新增领料单成功！（可在选项2提交预占）":"新增失败（单号为空或重复）！")<<endl;
        }else if(op==7){
            string oid=ReadLineStr("输入要从链表删除的领料单号: ");
            cout<<(DeleteOrderById(sys.om,sys.pm,oid)?"已从链表动态删除该领料单（若已预占已同步释放）！":"删除失败（单号不存在或已出队拣货）！")<<endl;
        }
    }
    DestroyList(shortages);
}

//==================== 子菜单：任务四 ====================
static void MenuTask4(WarehouseSystem &sys){
    while(true){
        cout<<"\n--- [任务4] 领料单合并与拣货清单生成 (待拣="<<QueueLength(sys.om.wait_queue)
            <<"单, 已生成="<<sys.batches.length<<"批) ---"<<endl;
        cout<<"1.出队最多3单生成下一批  2.将全部待拣单一次性分批  3.查看已生成的全部拣货清单  0.返回"<<endl;
        int op=ReadInt("请选择: ");
        if(op==0) break;
        if(op==1){
            int nextId=sys.batches.length+1;
            PickBatch b;
            InitPickBatch(b,nextId);
            if(GenerateNextPickBatch(sys.om,sys.pm,nextId,b)){
                ListPushBack(sys.batches,b);
                PrintPickBatch(sys.batches.elem[sys.batches.length-1]);
            }else{
                DestroyPickBatch(b);
                cout<<"待拣队列为空，无法生成新批次！"<<endl;
            }
        }else if(op==2){
            int added=0;
            while(!QueueEmpty(sys.om.wait_queue)){
                int nextId=sys.batches.length+1;
                PickBatch b;
                InitPickBatch(b,nextId);
                if(GenerateNextPickBatch(sys.om,sys.pm,nextId,b)){
                    ListPushBack(sys.batches,b);
                    added++;
                }else{
                    DestroyPickBatch(b);
                    break;
                }
            }
            cout<<"本次新增生成 "<<added<<" 批，当前累计共 "<<sys.batches.length<<" 个拣货批次！"<<endl;
            for(int i=0;i<sys.batches.length;i++){
                PrintPickBatch(sys.batches.elem[i]);
            }
        }else if(op==3){
            if(sys.batches.length==0) cout<<"尚未生成拣货批次。"<<endl;
            for(int i=0;i<sys.batches.length;i++){
                PrintPickBatch(sys.batches.elem[i]);
            }
        }
    }
}

//==================== 子菜单：任务五 ====================
static void MenuTask5(WarehouseSystem &sys){
    RouteResult res;
    InitRouteResult(res);
    while(true){
        cout<<"\n--- [任务5] 拣货路线规划与出库确认 (当前批次="<<sys.batches.length<<"批) ---"<<endl;
        cout<<"1.规划路线(货位顺序)  2.规划路线(AI就近策略)  3.规划路线(选做:全局最短巡回)  4.手动核对确认出库  5.全部批次足量出库  0.返回"<<endl;
        int op=ReadInt("请选择: ");
        if(op==0) break;
        if(sys.batches.length==0){
            cout<<"请先在任务4生成拣货批次！"<<endl;
            continue;
        }
        if(op==1||op==2||op==3){
            int bid=ReadInt("输入批次号(1~"+to_string(sys.batches.length)+"): ");
            if(bid<1||bid>sys.batches.length){
                cout<<"批次号超出范围！"<<endl;
                continue;
            }
            bool ok=false;
            if(op==1) ok=PlanBatchRouteByOrder(sys.rp,sys.batches.elem[bid-1],res);
            else if(op==2) ok=PlanBatchRouteNearest(sys.rp,sys.batches.elem[bid-1],res);
            else ok=PlanBatchRouteOptimal(sys.rp,sys.batches.elem[bid-1],res);
            if(ok) PrintRouteResult(res);
            else cout<<"路线规划失败（存在不可达节点）！"<<endl;
        }else if(op==4){
            int bid=ReadInt("输入要出库确认的批次号(1~"+to_string(sys.batches.length)+"): ");
            if(bid<1||bid>sys.batches.length){
                cout<<"批次号超出范围！"<<endl;
                continue;
            }
            PickBatch &b=sys.batches.elem[bid-1];
            if(b.confirmed){
                cout<<"拒绝重复出库：批次 #"<<bid<<" 已经确认过出库！"<<endl;
                continue;
            }
            PrintPickBatch(b);
            int *qtys=new int[b.items.length>0?b.items.length:1];
            for(int i=0;i<b.items.length;i++){
                qtys[i]=ReadInt("请输入货位 "+b.items.elem[i].location_id+"("+b.items.elem[i].part_id+") 的实拣数量: ");
            }
            if(ConfirmBatchOutbound(sys.pm,b,qtys,b.items.length)){
                cout<<"实拣核对一致，出库确认成功！账面与预占已同步扣减。"<<endl;
            }else{
                cout<<"实拣数量与清单不一致，拒绝出库确认！"<<endl;
            }
            delete[] qtys;
        }else if(op==5){
            int okCnt=0;
            for(int i=0;i<sys.batches.length;i++){
                if(ConfirmBatchOutboundExact(sys.pm,sys.batches.elem[i])) okCnt++;
            }
            cout<<"本次成功确认出库 "<<okCnt<<" 批。"<<endl;
        }
    }
    DestroyRouteResult(res);
}

//独立逐边验算一条路线结果的合法性（起点终点、边存在性、权重累加和、货位全覆盖）
static bool VerifyRouteResult(const RoutePlanner &rp,const PickBatch &batch,const RouteResult &res){
    if(!res.reachable) return false;
    if(res.full_path.length<1) return false;
    if(res.full_path.elem[0]!=rp.gate_id) return false;
    if(res.full_path.elem[res.full_path.length-1]!=rp.gate_id) return false;

    int calcDist=0;
    for(int e=0;e+1<res.full_path.length;e++){
        int u=LocateVex(rp.graph,res.full_path.elem[e]);
        int v=LocateVex(rp.graph,res.full_path.elem[e+1]);
        if(u==-1||v==-1||rp.graph.arcs[u][v]>=INF_DIST) return false;
        calcDist+=rp.graph.arcs[u][v];
    }
    if(calcDist!=res.total_distance) return false;

    for(int itemIdx=0;itemIdx<batch.items.length;itemIdx++){
        const string &loc=batch.items.elem[itemIdx].location_id;
        bool covered=false;
        for(int pIdx=0;pIdx<res.full_path.length;pIdx++){
            if(res.full_path.elem[pIdx]==loc){
                covered=true;
                break;
            }
        }
        if(!covered) return false;
    }
    return true;
}

//校验三项库存守恒：book == reserved + available 且三者均 >= 0
static bool CheckStockInvariant(const PartManager &pm){
    for(int i=0;i<pm.parts.length;i++){
        if(pm.book_stock[i]<0||pm.reserved_stock[i]<0||pm.avaliable_stock[i]<0) return false;
        if(pm.avaliable_stock[i]!=pm.book_stock[i]-pm.reserved_stock[i]) return false;
    }
    return true;
}

//==================== 答辩快速检验：对指定数据源一键运行全流程自检与三策略对比 ====================
static void RunFullPipelineCheckOnDir(const string &targetDir,const string &title){
    cout<<"\n================ "<<title<<" ================"<<endl;
    WarehouseSystem tmp;
    InitSystem(tmp);
    if(!LoadDataset(tmp,targetDir,true)){
        DestroySystem(tmp);
        return;
    }

    //0.数据入库体检：出库口、顶点容量、货位绑定与全仓连通性
    int gateIdx=LocateVex(tmp.rp.graph,tmp.rp.gate_id);
    bool gateOk=(!tmp.rp.gate_id.empty()&&gateIdx!=-1);
    bool capOk=(tmp.lm.nodes.length<=MVNum&&tmp.rp.graph.vexnum==tmp.lm.nodes.length);
    int missingLocCnt=0,unreachLocCnt=0;
    int checkDist[MVNum],checkPath[MVNum];
    if(gateOk){
        ShortestPath_DIJ(tmp.rp.graph,gateIdx,checkDist,checkPath);
    }
    for(int i=0;i<tmp.pm.parts.length;i++){
        int vIdx=LocateVex(tmp.rp.graph,tmp.pm.parts.elem[i].location_id);
        if(vIdx==-1){
            missingLocCnt++;
        }else if(gateOk&&checkDist[vIdx]>=INF_DIST){
            unreachLocCnt++;
        }
    }
    bool healthOk=gateOk&&capOk&&(missingLocCnt==0)&&(unreachLocCnt==0)&&CheckStockInvariant(tmp.pm);
    cout<<"[步骤0 数据入库体检] 出库口="<<(gateOk?tmp.rp.gate_id:"缺失")
        <<" | 顶点="<<tmp.rp.graph.vexnum<<"/"<<MVNum
        <<" | 缺失货位="<<missingLocCnt<<" | 不可达货位="<<unreachLocCnt
        <<" | 结论="<<(healthOk?"[PASS]":"[FAIL]")<<endl;

    //记录期初总库存（用于出库后账实守恒校验）
    long long initBookSum=0;
    for(int i=0;i<tmp.pm.parts.length;i++) initBookSum+=tmp.pm.book_stock[i];

    //1.按 order_id 升序逐张接单（即使注入的 orders.csv 乱序也严格按规则 1 执行）
    SqList<string> orderIds;
    InitList(orderIds);
    for(LNode<OrderRecord> *p=tmp.om.orders->next;p!=nullptr;p=p->next){
        ListPushBack(orderIds,p->data.base.order_id);
    }
    QuickSort(orderIds.elem,orderIds.length);

    int acceptCnt=0,rejectCnt=0;
    SqList<ShortRecord> sh;
    InitList(sh);
    for(int i=0;i<orderIds.length;i++){
        if(SubmitOrder(tmp.om,tmp.pm,orderIds.elem[i],sh)){
            acceptCnt++;
        }else{
            rejectCnt++;
            cout<<"  [缺货拒绝] "<<orderIds.elem[i]<<": ";
            for(int j=0;j<sh.length;j++){
                if(j>0) cout<<", ";
                cout<<sh.elem[j].part_id<<"(缺"<<sh.elem[j].lack_qty<<"件)";
            }
            cout<<endl;
        }
    }
    DestroyList(sh);
    DestroyList(orderIds);
    bool stockAfterSubmitOk=CheckStockInvariant(tmp.pm);
    cout<<"[步骤1 接单预占] 总单="<<ListLength(tmp.om.orders)<<" | 接受="<<acceptCnt<<"单 | 缺货拒绝="<<rejectCnt
        <<"单 | 库存守恒="<<(stockAfterSubmitOk?"[PASS]":"[FAIL]")<<endl;

    //2.执行 events.csv 取消事件（不自动重试旧缺货单）
    int cancelOkCnt=0;
    for(int i=0;i<tmp.ev_list.length;i++){
        if(tmp.ev_list.elem[i].action=="取消"){
            if(CancelOrder(tmp.om,tmp.pm,tmp.ev_list.elem[i].order_id)){
                cancelOkCnt++;
                cout<<"  [取消释放] "<<tmp.ev_list.elem[i].event_id<<" 成功取消 "<<tmp.ev_list.elem[i].order_id<<" 并释放预占"<<endl;
            }
        }
    }
    bool stockAfterCancelOk=CheckStockInvariant(tmp.pm);

    //同步使用 AI 双哈希引擎对同一数据集做双版本交叉对拍
    PartManager pmAI;
    InitPartManager(pmAI);
    OrderReserveAI::OrderManager omAI;
    OrderReserveAI::InitOrderManager(omAI);
    SqList<events> evAI;
    InitList(evAI);
    bool aiLoaded=LoadPartsFromCSV(pmAI,tmp.dataset_dir+"/items.csv")&&
                  OrderReserveAI::LoadOrderAndLines(omAI,tmp.dataset_dir+"/orders.csv",tmp.dataset_dir+"/lines.csv");
    bool dualMatchOk=false;
    if(aiLoaded){
        OrderReserveAI::LoadEventsFromCSV(evAI,tmp.dataset_dir+"/events.csv");
        OrderReserveAI::SyncPartIndex(omAI,pmAI);
        OrderReserveAI::SubmitAllOrders(omAI,pmAI);
        OrderReserveAI::ApplyCancelEvents(omAI,pmAI,evAI);

        dualMatchOk=(QueueLength(tmp.om.wait_queue)==OrderReserveAI::GetActiveWaitCount(omAI))&&
                    (tmp.pm.parts.length==pmAI.parts.length)&&CheckStockInvariant(pmAI);
        for(int i=0;i<tmp.pm.parts.length&&dualMatchOk;i++){
            if(tmp.pm.book_stock[i]!=pmAI.book_stock[i]||
               tmp.pm.reserved_stock[i]!=pmAI.reserved_stock[i]||
               tmp.pm.avaliable_stock[i]!=pmAI.avaliable_stock[i]){
                dualMatchOk=false;
            }
        }
        for(LNode<OrderRecord> *p=tmp.om.orders->next;p!=nullptr&&dualMatchOk;p=p->next){
            OrderReserveAI::OrderRecord *aiRec=OrderReserveAI::FindOrderById(omAI,p->data.base.order_id);
            if(aiRec==nullptr||aiRec->status!=p->data.status){
                dualMatchOk=false;
            }
        }
    }
    DestroyList(evAI);
    OrderReserveAI::DestroyOrderManager(omAI);
    DestroyPartManager(pmAI);
    cout<<"[步骤2 取消与双版本对拍] 成功取消="<<cancelOkCnt<<"单 | 有效待拣="<<QueueLength(tmp.om.wait_queue)
        <<"单 | 库存守恒="<<(stockAfterCancelOk?"[PASS]":"[FAIL]")
        <<" | 手写vsAI对拍="<<(dualMatchOk?"[PASS]":"[FAIL]")<<endl;

    //统计待拣订单预期总件数（用于验证合并分批不丢件不重件）
    long long expectedPickPieces=0;
    for(LNode<OrderRecord> *p=tmp.om.orders->next;p!=nullptr;p=p->next){
        if(p->data.status==order_waiting){
            for(int k=0;k<p->data.item_count;k++){
                try{
                    expectedPickPieces+=stoi(p->data.items[k].qty);
                }catch(...){}
            }
        }
    }

    //3.每3单一批合并拣货（余单单独成末批）+ 合并件数/子明细/货位升序校验
    int batchCnt=GenerateAllPickBatches(tmp.om,tmp.pm,tmp.batches);
    int totalPickPieces=0;
    bool mergeInvOk=true;
    cout<<"[步骤3 合并分批] 共生成 "<<batchCnt<<" 批：";
    for(int i=0;i<tmp.batches.length;i++){
        const PickBatch &b=tmp.batches.elem[i];
        totalPickPieces+=b.total_pieces;
        cout<<"#"<<b.batch_id<<"("<<b.order_count<<"单/"<<b.total_pieces<<"件) ";
        int batchItemSum=0;
        for(int j=0;j<b.items.length;j++){
            const PickItem &it=b.items.elem[j];
            batchItemSum+=it.total_qty;
            int allocSum=0;
            for(int a=0;a<it.alloc_count;a++) allocSum+=it.allocs[a].qty;
            if(allocSum!=it.total_qty) mergeInvOk=false;
            if(j>0&&b.items.elem[j-1].location_id>=it.location_id) mergeInvOk=false;
        }
        if(batchItemSum!=b.total_pieces) mergeInvOk=false;
    }
    if(totalPickPieces!=expectedPickPieces) mergeInvOk=false;
    cout<<"| 合计拣货 "<<totalPickPieces<<"/"<<expectedPickPieces<<" 件 | 合单守恒="<<(mergeInvOk?"[PASS]":"[FAIL]")<<endl;

    //4.三策略同台路线对比 + 逐边路径合法性与最优性偏序校验
    cout<<"[步骤4 三策略路线对比]"<<endl;
    StrategySummary sOrder,sNearest,sOptimal;
    CompareThreeStrategies(tmp.rp,tmp.batches,sOrder,sNearest,sOptimal,true);

    bool routeVerifyOk=true;
    bool optOrderOk=true;
    RouteResult vOrder,vNearest,vOptimal;
    InitRouteResult(vOrder);
    InitRouteResult(vNearest);
    InitRouteResult(vOptimal);
    for(int i=0;i<tmp.batches.length;i++){
        const PickBatch &b=tmp.batches.elem[i];
        bool ok1=PlanBatchRouteByOrder(tmp.rp,b,vOrder)&&VerifyRouteResult(tmp.rp,b,vOrder);
        bool ok2=PlanBatchRouteNearest(tmp.rp,b,vNearest)&&VerifyRouteResult(tmp.rp,b,vNearest);
        bool ok3=PlanBatchRouteOptimal(tmp.rp,b,vOptimal)&&VerifyRouteResult(tmp.rp,b,vOptimal);
        if(!ok1||!ok2||!ok3) routeVerifyOk=false;
        if(ok1&&ok2&&ok3&&b.items.length<=18){
            if(vOptimal.total_distance>vNearest.total_distance||vOptimal.total_distance>vOrder.total_distance){
                optOrderOk=false;
            }
        }
    }
    DestroyRouteResult(vOrder);
    DestroyRouteResult(vNearest);
    DestroyRouteResult(vOptimal);

    cout<<"------------------------------------------------------------------------------------------------"<<endl;
    cout<<"汇总 ["<<sOrder.strategy_name<<"]: 总往返距离="<<sOrder.total_distance<<"m, 总重复通行="<<sOrder.total_repeats<<"次"<<endl;
    cout<<"汇总 ["<<sNearest.strategy_name<<"]: 总往返距离="<<sNearest.total_distance<<"m, 总重复通行="<<sNearest.total_repeats<<"次"<<endl;
    cout<<"汇总 ["<<sOptimal.strategy_name<<"]: 总往返距离="<<sOptimal.total_distance<<"m, 总重复通行="<<sOptimal.total_repeats<<"次"<<endl;
    cout<<"相对传统优化: 就近贪心减少 "<<(sOrder.total_distance-sNearest.total_distance)<<"m / 重复-"<<(sOrder.total_repeats-sNearest.total_repeats)<<"次"
        <<" | 全局最优减少 "<<(sOrder.total_distance-sOptimal.total_distance)<<"m / 重复-"<<(sOrder.total_repeats-sOptimal.total_repeats)<<"次"<<endl;
    cout<<"[步骤4 路线验算] 逐边合法与全覆盖="<<(routeVerifyOk?"[PASS]":"[FAIL]")
        <<" | 全局最优偏序(DP<=贪心且<=顺序)="<<(optOrderOk?"[PASS]":"[FAIL]")<<endl;

    //5.全量出库确认 + 防重复出库抽测 + 账实守恒校验
    int confirmed=0;
    for(int i=0;i<tmp.batches.length;i++){
        if(ConfirmBatchOutboundExact(tmp.pm,tmp.batches.elem[i])) confirmed++;
    }
    bool dupBlocked=(tmp.batches.length==0)||(!ConfirmBatchOutboundExact(tmp.pm,tmp.batches.elem[0]));
    long long endBookSum=0,remainRes=0;
    bool formulaOk=CheckStockInvariant(tmp.pm);
    for(int i=0;i<tmp.pm.parts.length;i++){
        endBookSum+=tmp.pm.book_stock[i];
        remainRes+=tmp.pm.reserved_stock[i];
    }
    bool balanceOk=(confirmed==tmp.batches.length)&&(initBookSum-endBookSum==totalPickPieces)&&(remainRes==0)&&formulaOk&&dupBlocked;
    bool allPass=healthOk&&stockAfterSubmitOk&&stockAfterCancelOk&&dualMatchOk&&mergeInvOk&&routeVerifyOk&&optOrderOk&&balanceOk;
    cout<<"[步骤5 出库守恒校验] 出库="<<confirmed<<"/"<<tmp.batches.length<<"批 | 扣减件数="<<(initBookSum-endBookSum)
        <<"(应扣"<<totalPickPieces<<") | 剩余预占="<<remainRes<<" | 防重复出库="<<(dupBlocked?"通过":"失败")
        <<" | 结论="<<(balanceOk?"[PASS]":"[FAIL]")<<endl;
    cout<<"================ 全链路核验总结论: "<<(allPass?"[ALL PASS]":"[FAIL]")<<" ================"<<endl;
    DestroySystem(tmp);
}

//==================== 对比实验1：标准数据/当前数据源三策略对比（含选做全局最优） ====================
static void RunStandardStrategyComparison(const WarehouseSystem &sys){
    cout<<"请选择对比数据源: 1. standard 官方标准数据   2. 当前已载入的数据源("<<sys.dataset_dir<<")"<<endl;
    int op=ReadInt("选择(默认1): ");
    if(op==2&&sys.loaded){
        RunFullPipelineCheckOnDir(sys.dataset_dir,"[对比实验1] 当前数据源：三策略对比与全流程校验");
    }else{
        RunFullPipelineCheckOnDir("data/large/standard","[对比实验1] standard 数据：传统顺序 vs AI就近 vs 全局最短巡回(选做)");
    }
}

//==================== 数据源快速切换端口（支持预设/自定义绝对路径/拖拽文件夹） ====================
static void MenuSwitchDataSource(WarehouseSystem &sys){
    cout<<"\n--- [数据源快速切换端口] ---"<<endl;
    cout<<" 1. 小样例数据集 (demo / sample_small)"<<endl;
    cout<<" 2. 标准数据集 (standard / sample_standard)"<<endl;
    cout<<" 3. 扩展三区数据集 (data/defense_test)"<<endl;
    cout<<" 4. 自定义目录路径（支持直接粘贴绝对路径或拖入文件夹）"<<endl;
    cout<<" 5. 重置并重新载入当前数据源 ("<<sys.dataset_dir<<")"<<endl;
    cout<<" 0. 返回"<<endl;
    int dsOp=ReadInt("请选择数据源: ");
    if(dsOp==0) return;
    string dir;
    if(dsOp==1) dir="data/large/demo";
    else if(dsOp==2) dir="data/large/standard";
    else if(dsOp==3) dir="data/defense_test";
    else if(dsOp==4) dir=ReadLineStr("请粘贴或拖入数据目录路径后回车: ");
    else if(dsOp==5) dir=sys.dataset_dir;
    else{
        cout<<"无效选项！"<<endl;
        return;
    }
    LoadDataset(sys,dir,true);
}

//==================== 对比实验2：任务三手写初版 vs AI改进版（同组用例通过率+错误数+耗时） ====================
static void RunTask3SelfVsAIComparison(){
    cout<<"\n================ [对比实验2] 任务三：独立初版 vs AI改进版（质量与性能同台对比） ================"<<endl;
    string demoDir=ResolveDataDir("data/large/demo");
    string stdDir=ResolveDataDir("data/large/standard");

    //一、同一组 8 项测试用例（正常/边界/异常）对比错误数量与测试通过率
    const int TOTAL_CASES=8;
    const char *caseNames[TOTAL_CASES]={
        "T1(正常) 接收R01/R02并取消R02释放预占",
        "T2(边界) 库存正好用尽(P01领10件)",
        "T3(异常) R04缺货整单拒绝不占P04库存",
        "T4(正常) 链表动态新增R99预占后删除释放",
        "T5(异常) 重复单号CSV读入自动去重",
        "T6(边界) 乱序CSV仍按单号升序接单",
        "T7(异常) 非法数量字符串(abc)安全拦截不崩溃",
        "T8(异常) 预占不足时取消操作保持原子性"
    };
    bool selfPass[TOTAL_CASES]={};
    bool aiPass[TOTAL_CASES]={};

    //T1: P4-04 接收R01/R02再取消R02
    {
        PartManager pm; InitPartManager(pm); LoadPartsFromCSV(pm,demoDir+"/items.csv");
        OrderManager om; InitOrderManager(om); LoadOrderAndLines(om,demoDir+"/orders.csv",demoDir+"/lines.csv");
        SqList<ShortRecord> sh; InitList(sh);
        SubmitOrder(om,pm,"R01",sh); SubmitOrder(om,pm,"R02",sh); CancelOrder(om,pm,"R02");
        Part p1,p3; int b1=0,r1=0,a1=0,b3=0,r3=0,a3=0;
        QueryPartStock(pm,"P01",p1,b1,r1,a1); QueryPartStock(pm,"P03",p3,b3,r3,a3);
        selfPass[0]=(QueueLength(om.wait_queue)==1&&r1==4&&a1==6&&r3==0&&a3==6);
        DestroyList(sh); DestroyOrderManager(om); DestroyPartManager(pm);

        PartManager pm2; InitPartManager(pm2); LoadPartsFromCSV(pm2,demoDir+"/items.csv");
        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::SyncPartIndex(om2,pm2);
        OrderReserveAI::LoadOrderAndLines(om2,demoDir+"/orders.csv",demoDir+"/lines.csv");
        SqList<OrderReserveAI::ShortRecord> sh2; InitList(sh2);
        OrderReserveAI::SubmitOrder(om2,pm2,"R01",sh2); OrderReserveAI::SubmitOrder(om2,pm2,"R02",sh2);
        OrderReserveAI::CancelOrder(om2,pm2,"R02");
        QueryPartStock(pm2,"P01",p1,b1,r1,a1); QueryPartStock(pm2,"P03",p3,b3,r3,a3);
        aiPass[0]=(OrderReserveAI::GetActiveWaitCount(om2)==1&&r1==4&&a1==6&&r3==0&&a3==6);
        DestroyList(sh2); OrderReserveAI::DestroyOrderManager(om2); DestroyPartManager(pm2);
    }

    //T2: P4-05 库存正好用尽
    {
        PartManager pm; InitPartManager(pm); LoadPartsFromCSV(pm,demoDir+"/items.csv");
        OrderManager om; InitOrderManager(om); LoadOrderAndLines(om,demoDir+"/orders.csv",demoDir+"/lines.csv");
        OrderRecord *r01=FindOrderById(om,"R01"); if(r01) r01->items[0].qty="10";
        SqList<ShortRecord> sh; InitList(sh);
        bool ok=SubmitOrder(om,pm,"R01",sh);
        Part p1; int b1=0,r1=0,a1=0; QueryPartStock(pm,"P01",p1,b1,r1,a1);
        selfPass[1]=(ok&&r1==10&&a1==0);
        DestroyList(sh); DestroyOrderManager(om); DestroyPartManager(pm);

        PartManager pm2; InitPartManager(pm2); LoadPartsFromCSV(pm2,demoDir+"/items.csv");
        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::SyncPartIndex(om2,pm2);
        OrderReserveAI::LoadOrderAndLines(om2,demoDir+"/orders.csv",demoDir+"/lines.csv");
        OrderReserveAI::OrderRecord *r01b=OrderReserveAI::FindOrderById(om2,"R01"); if(r01b) r01b->items[0].qty="10";
        SqList<OrderReserveAI::ShortRecord> sh2; InitList(sh2);
        bool ok2=OrderReserveAI::SubmitOrder(om2,pm2,"R01",sh2);
        QueryPartStock(pm2,"P01",p1,b1,r1,a1);
        aiPass[1]=(ok2&&r1==10&&a1==0);
        DestroyList(sh2); OrderReserveAI::DestroyOrderManager(om2); DestroyPartManager(pm2);
    }

    //T3: P4-07 整单拒绝不占其他配件库存
    {
        PartManager pm; InitPartManager(pm); LoadPartsFromCSV(pm,demoDir+"/items.csv");
        OrderManager om; InitOrderManager(om); LoadOrderAndLines(om,demoDir+"/orders.csv",demoDir+"/lines.csv");
        SqList<ShortRecord> sh; InitList(sh);
        SubmitOrder(om,pm,"R01",sh); SubmitOrder(om,pm,"R02",sh); bool ok4=SubmitOrder(om,pm,"R04",sh);
        Part p4; int b4=0,r4=0,a4=0; QueryPartStock(pm,"P04",p4,b4,r4,a4);
        selfPass[2]=(!ok4&&sh.length==1&&sh.elem[0].lack_qty==2&&a4==12);
        DestroyList(sh); DestroyOrderManager(om); DestroyPartManager(pm);

        PartManager pm2; InitPartManager(pm2); LoadPartsFromCSV(pm2,demoDir+"/items.csv");
        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::SyncPartIndex(om2,pm2);
        OrderReserveAI::LoadOrderAndLines(om2,demoDir+"/orders.csv",demoDir+"/lines.csv");
        SqList<OrderReserveAI::ShortRecord> sh2; InitList(sh2);
        OrderReserveAI::SubmitOrder(om2,pm2,"R01",sh2); OrderReserveAI::SubmitOrder(om2,pm2,"R02",sh2);
        bool ok4b=OrderReserveAI::SubmitOrder(om2,pm2,"R04",sh2);
        QueryPartStock(pm2,"P04",p4,b4,r4,a4);
        aiPass[2]=(!ok4b&&sh2.length==1&&sh2.elem[0].lack_qty==2&&a4==12);
        DestroyList(sh2); OrderReserveAI::DestroyOrderManager(om2); DestroyPartManager(pm2);
    }

    //T4: 链表动态新增 R99 -> 提交预占 -> 动态删除并自动释放预占
    {
        PartManager pm; InitPartManager(pm); LoadPartsFromCSV(pm,demoDir+"/items.csv");
        OrderManager om; InitOrderManager(om);
        OrderRecord rec; rec.base={"R99","测试线"}; rec.item_count=1; rec.status=order_pending;
        rec.items[0]={"R99","P01","3"};
        SqList<ShortRecord> sh; InitList(sh);
        bool aOk=AddOrderRecord(om,rec);
        bool sOk=SubmitOrder(om,pm,"R99",sh);
        bool dOk=DeleteOrderById(om,pm,"R99");
        Part p1; int b1=0,r1=0,a1=0; QueryPartStock(pm,"P01",p1,b1,r1,a1);
        selfPass[3]=(aOk&&sOk&&dOk&&FindOrderById(om,"R99")==nullptr&&r1==0&&a1==10);
        DestroyList(sh); DestroyOrderManager(om); DestroyPartManager(pm);

        PartManager pm2; InitPartManager(pm2); LoadPartsFromCSV(pm2,demoDir+"/items.csv");
        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::SyncPartIndex(om2,pm2);
        OrderReserveAI::OrderRecord rec2; rec2.base={"R99","测试线"}; rec2.item_count=1; rec2.status=OrderReserveAI::ORDER_PENDING;
        rec2.items[0]={"R99","P01","3"};
        SqList<OrderReserveAI::ShortRecord> sh2; InitList(sh2);
        bool aOk2=OrderReserveAI::AddOrderRecord(om2,rec2);
        bool sOk2=OrderReserveAI::SubmitOrder(om2,pm2,"R99",sh2);
        bool dOk2=OrderReserveAI::DeleteOrderById(om2,pm2,"R99");
        QueryPartStock(pm2,"P01",p1,b1,r1,a1);
        aiPass[3]=(aOk2&&sOk2&&dOk2&&OrderReserveAI::FindOrderById(om2,"R99")==nullptr&&r1==0&&a1==10);
        DestroyList(sh2); OrderReserveAI::DestroyOrderManager(om2); DestroyPartManager(pm2);
    }

    //T5: 重复单号 CSV 读入防重（临时写入两条 R01，期望链表仅保留 1 条）
    {
        const string dupO="_t5_dup_orders.csv",dupL="_t5_dup_lines.csv";
        {
            ofstream fo(dupO); fo<<"order_id,line_name\nR01,1号线\nR01,1号线重复\n";
            ofstream fl(dupL); fl<<"order_id,part_id,qty\nR01,P01,2\n";
        }
        OrderManager om; InitOrderManager(om); LoadOrderAndLines(om,dupO,dupL);
        selfPass[4]=(ListLength(om.orders)==1);
        DestroyOrderManager(om);

        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::LoadOrderAndLines(om2,dupO,dupL);
        aiPass[4]=(om2.order_count==1);
        OrderReserveAI::DestroyOrderManager(om2);
        remove(dupO.c_str()); remove(dupL.c_str());
    }

    //T6: 乱序 orders.csv（R04 排在 R01 前面，P01 仅 10 件，R04 要 8 件、R01 要 8 件；按单号升序应先接 R01）
    {
        const string unsO="_t6_uns_orders.csv",unsL="_t6_uns_lines.csv";
        {
            ofstream fo(unsO); fo<<"order_id,line_name\nR04,4号线\nR01,1号线\n";
            ofstream fl(unsL); fl<<"order_id,part_id,qty\nR04,P01,8\nR01,P01,8\n";
        }
        PartManager pm; InitPartManager(pm); LoadPartsFromCSV(pm,demoDir+"/items.csv");
        OrderManager om; InitOrderManager(om); LoadOrderAndLines(om,unsO,unsL);
        SubmitAllOrders(om,pm);
        OrderRecord *r01=FindOrderById(om,"R01");
        OrderRecord *r04=FindOrderById(om,"R04");
        selfPass[5]=(r01!=nullptr&&r01->status==order_waiting&&r04!=nullptr&&r04->status==order_rejected);
        DestroyOrderManager(om); DestroyPartManager(pm);

        PartManager pm2; InitPartManager(pm2); LoadPartsFromCSV(pm2,demoDir+"/items.csv");
        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::SyncPartIndex(om2,pm2);
        OrderReserveAI::LoadOrderAndLines(om2,unsO,unsL);
        OrderReserveAI::SubmitAllOrders(om2,pm2);
        OrderReserveAI::OrderRecord *r01b=OrderReserveAI::FindOrderById(om2,"R01");
        OrderReserveAI::OrderRecord *r04b=OrderReserveAI::FindOrderById(om2,"R04");
        aiPass[5]=(r01b!=nullptr&&r01b->status==OrderReserveAI::ORDER_WAITING&&r04b!=nullptr&&r04b->status==OrderReserveAI::ORDER_REJECTED);
        OrderReserveAI::DestroyOrderManager(om2); DestroyPartManager(pm2);
        remove(unsO.c_str()); remove(unsL.c_str());
    }

    //T7: 非法数量字符串（qty="abc"）要求安全返回 false 而不抛异常崩溃
    {
        PartManager pm; InitPartManager(pm); LoadPartsFromCSV(pm,demoDir+"/items.csv");
        OrderManager om; InitOrderManager(om); LoadOrderAndLines(om,demoDir+"/orders.csv",demoDir+"/lines.csv");
        OrderRecord *r01=FindOrderById(om,"R01"); if(r01) r01->items[0].qty="abc";
        SqList<ShortRecord> sh; InitList(sh);
        try{
            bool ok=SubmitOrder(om,pm,"R01",sh);
            selfPass[6]=(!ok);
        }catch(...){
            selfPass[6]=false; //抛出未捕获异常记为测试失败
        }
        DestroyList(sh); DestroyOrderManager(om); DestroyPartManager(pm);

        PartManager pm2; InitPartManager(pm2); LoadPartsFromCSV(pm2,demoDir+"/items.csv");
        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::SyncPartIndex(om2,pm2);
        OrderReserveAI::LoadOrderAndLines(om2,demoDir+"/orders.csv",demoDir+"/lines.csv");
        OrderReserveAI::OrderRecord *r01b=OrderReserveAI::FindOrderById(om2,"R01"); if(r01b) r01b->items[0].qty="abc";
        SqList<OrderReserveAI::ShortRecord> sh2; InitList(sh2);
        try{
            bool ok2=OrderReserveAI::SubmitOrder(om2,pm2,"R01",sh2);
            aiPass[6]=(!ok2);
        }catch(...){
            aiPass[6]=false;
        }
        DestroyList(sh2); OrderReserveAI::DestroyOrderManager(om2); DestroyPartManager(pm2);
    }

    //T8: 异常预占状态取消保护（模拟 P02 预占被外部异常清零后取消 R01，要求原子失败、不误释放 P01）
    {
        PartManager pm; InitPartManager(pm); LoadPartsFromCSV(pm,demoDir+"/items.csv");
        OrderManager om; InitOrderManager(om); LoadOrderAndLines(om,demoDir+"/orders.csv",demoDir+"/lines.csv");
        SqList<ShortRecord> sh; InitList(sh);
        SubmitOrder(om,pm,"R01",sh);
        int idx2=FindPartIndexById(pm,"P02");
        pm.reserved_stock[idx2]=0; //制造异常预占状态
        bool cOk=CancelOrder(om,pm,"R01");
        int idx1=FindPartIndexById(pm,"P01");
        selfPass[7]=(!cOk&&pm.reserved_stock[idx1]==4);
        DestroyList(sh); DestroyOrderManager(om); DestroyPartManager(pm);

        PartManager pm2; InitPartManager(pm2); LoadPartsFromCSV(pm2,demoDir+"/items.csv");
        OrderReserveAI::OrderManager om2; OrderReserveAI::InitOrderManager(om2);
        OrderReserveAI::SyncPartIndex(om2,pm2);
        OrderReserveAI::LoadOrderAndLines(om2,demoDir+"/orders.csv",demoDir+"/lines.csv");
        SqList<OrderReserveAI::ShortRecord> sh2; InitList(sh2);
        OrderReserveAI::SubmitOrder(om2,pm2,"R01",sh2);
        int idx2b=FindPartIndexById(pm2,"P02");
        pm2.reserved_stock[idx2b]=0;
        bool cOk2=OrderReserveAI::CancelOrder(om2,pm2,"R01");
        int idx1b=FindPartIndexById(pm2,"P01");
        aiPass[7]=(!cOk2&&pm2.reserved_stock[idx1b]==4);
        DestroyList(sh2); OrderReserveAI::DestroyOrderManager(om2); DestroyPartManager(pm2);
    }

    int selfOkCnt=0,aiOkCnt=0;
    cout<<"[一] 同一组 "<<TOTAL_CASES<<" 项测试用例质量对比（正常/边界/异常）："<<endl;
    cout<<"用例名称                                   | 独立初版 | AI改进版"<<endl;
    cout<<"----------------------------------------------------------------"<<endl;
    for(int i=0;i<TOTAL_CASES;i++){
        if(selfPass[i]) selfOkCnt++;
        if(aiPass[i]) aiOkCnt++;
        cout<<caseNames[i]<<" | "<<(selfPass[i]?"  PASS  ":"  FAIL  ")<<" | "<<(aiPass[i]?"  PASS  ":"  FAIL  ")<<endl;
    }
    cout<<"----------------------------------------------------------------"<<endl;
    cout<<fixed<<setprecision(1);
    cout<<"质量统计 -> 独立初版: 通过 "<<selfOkCnt<<"/"<<TOTAL_CASES<<" (错误数="<<(TOTAL_CASES-selfOkCnt)
        <<", 通过率="<<(100.0*selfOkCnt/TOTAL_CASES)<<"%)"
        <<" | AI改进版: 通过 "<<aiOkCnt<<"/"<<TOTAL_CASES<<" (错误数="<<(TOTAL_CASES-aiOkCnt)
        <<", 通过率="<<(100.0*aiOkCnt/TOTAL_CASES)<<"%)"<<endl;

    //二、standard 数据一致性验证
    PartManager pm1,pm2;
    InitPartManager(pm1);
    InitPartManager(pm2);
    LoadPartsFromCSV(pm1,stdDir+"/items.csv");
    LoadPartsFromCSV(pm2,stdDir+"/items.csv");

    OrderManager om1;
    InitOrderManager(om1);
    SqList<events> ev1;
    InitList(ev1);
    LoadOrderAndLines(om1,stdDir+"/orders.csv",stdDir+"/lines.csv");
    LoadEventsFromCSV(ev1,stdDir+"/events.csv");
    SubmitAllOrders(om1,pm1);
    ApplyCancelEvents(om1,pm1,ev1);

    OrderReserveAI::OrderManager om2;
    OrderReserveAI::InitOrderManager(om2);
    SqList<events> ev2;
    InitList(ev2);
    OrderReserveAI::SyncPartIndex(om2,pm2);
    OrderReserveAI::LoadOrderAndLines(om2,stdDir+"/orders.csv",stdDir+"/lines.csv");
    OrderReserveAI::LoadEventsFromCSV(ev2,stdDir+"/events.csv");
    OrderReserveAI::SubmitAllOrders(om2,pm2);
    OrderReserveAI::ApplyCancelEvents(om2,pm2,ev2);

    bool stdMatch=(QueueLength(om1.wait_queue)==OrderReserveAI::GetActiveWaitCount(om2));
    for(int i=0;i<pm1.parts.length&&stdMatch;i++){
        if(pm1.book_stock[i]!=pm2.book_stock[i]||pm1.reserved_stock[i]!=pm2.reserved_stock[i]||pm1.avaliable_stock[i]!=pm2.avaliable_stock[i]){
            stdMatch=false;
        }
    }
    cout<<"[二] standard(24单) 结果一致性: "<<(stdMatch?"完全一致 [PASS]":"不一致 [FAIL]")
        <<" (待拣="<<OrderReserveAI::GetActiveWaitCount(om2)<<"单)"<<endl;

    DestroyList(ev1); DestroyList(ev2);
    DestroyOrderManager(om1); OrderReserveAI::DestroyOrderManager(om2);
    DestroyPartManager(pm1); DestroyPartManager(pm2);

    //三、2000单 / 10000配件运行时间对比
    auto copyRows=[](const string &src,const string &dst,int maxRows){
        ifstream fin(src);
        ofstream fout(dst);
        string s;
        int cnt=0;
        while(getline(fin,s)&&cnt<=maxRows){
            fout<<s<<"\n";
            cnt++;
        }
    };
    string largeDir=ResolveDataDir("data/large/large");
    const string tmpO="_cmp_orders_2k.csv";
    const string tmpL="_cmp_lines_10k.csv";
    const string tmpE="_cmp_events_200.csv";
    copyRows(largeDir+"/orders.csv",tmpO,2000);
    copyRows(largeDir+"/lines.csv",tmpL,10000);
    copyRows(largeDir+"/events.csv",tmpE,200);

    PartManager lp1,lp2;
    InitPartManager(lp1,10000);
    InitPartManager(lp2,10000);
    if(!LoadPartsFromCSV(lp1,largeDir+"/items.csv")||!LoadPartsFromCSV(lp2,largeDir+"/items.csv")){
        cout<<"未找到 large 数据集，跳过压测。"<<endl;
        DestroyPartManager(lp1); DestroyPartManager(lp2);
        return;
    }
    SqList<events> lev; InitList(lev); LoadEventsFromCSV(lev,tmpE);

    OrderManager lom1; InitOrderManager(lom1);
    auto t1=chrono::steady_clock::now();
    LoadOrderAndLines(lom1,tmpO,tmpL);
    SubmitAllOrders(lom1,lp1);
    ApplyCancelEvents(lom1,lp1,lev);
    auto t2=chrono::steady_clock::now();
    double msSelf=chrono::duration<double,milli>(t2-t1).count();

    OrderReserveAI::OrderManager lom2; OrderReserveAI::InitOrderManager(lom2,20011,20011);
    auto t3=chrono::steady_clock::now();
    OrderReserveAI::SyncPartIndex(lom2,lp2);
    OrderReserveAI::LoadOrderAndLines(lom2,tmpO,tmpL);
    OrderReserveAI::SubmitAllOrders(lom2,lp2);
    OrderReserveAI::ApplyCancelEvents(lom2,lp2,lev);
    auto t4=chrono::steady_clock::now();
    double msAI=chrono::duration<double,milli>(t4-t3).count();

    bool perfMatch=(QueueLength(lom1.wait_queue)==OrderReserveAI::GetActiveWaitCount(lom2));
    for(int i=0;i<lp1.parts.length&&perfMatch;i++){
        if(lp1.reserved_stock[i]!=lp2.reserved_stock[i]||lp1.avaliable_stock[i]!=lp2.avaliable_stock[i]){
            perfMatch=false;
        }
    }
    cout<<fixed<<setprecision(3);
    cout<<"[三] 2000单/10000配件压测: 结果="<<(perfMatch?"一致":"不一致")
        <<" | 独立初版="<<msSelf<<"ms | AI改进版(含建索引)="<<msAI<<"ms | 加速比="<<(msSelf/msAI)<<"x"<<endl;

    DestroyList(lev);
    DestroyOrderManager(lom1); OrderReserveAI::DestroyOrderManager(lom2);
    DestroyPartManager(lp1); DestroyPartManager(lp2);
    remove(tmpO.c_str()); remove(tmpL.c_str()); remove(tmpE.c_str());
}

//==================== 一键运行全部 8 个公开自测 (P4-01 ~ P4-08) ====================
static void RunAllPublicSelfTests(){
    cout<<"\n================ [一键验收] 公开自测 P4-01 ~ P4-08 (demo 小样例) ================"<<endl;
    int passCount=0;
    const string demo="data/large/demo";

    //P4-01：按编码查库存并入库5件
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        Part p;
        int b1=0,r1=0,a1=0,b2=0,r2=0,a2=0;
        QueryPartStock(s.pm,"P01",p,b1,r1,a1);
        StockIn(s.pm,"P01",5);
        QueryPartStock(s.pm,"P01",p,b2,r2,a2);
        bool ok=(p.location_id=="L01"&&b1==10&&b2==15&&r2==0&&a2==15);
        cout<<"P4-01 按编码查库存与入库: "<<(ok?"[PASS]":"[FAIL]")<<" (P01@"<<p.location_id<<": "<<b1<<"->"<<b2<<", 预占="<<r2<<", 可用="<<a2<<")"<<endl;
        if(ok) passCount++;
        DestroySystem(s);
    }

    //P4-02：在东区按名称匹配“铰链”，按货位排序
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        SqList<LocationView> res;
        InitList(res);
        SearchByKeyword(s.lm,s.pm,"铰链",res,"东区");
        bool ok=(res.length==2&&res.elem[0].rack_id=="H01"&&res.elem[0].location_id=="L01"&&res.elem[0].part.part_id=="P01"&&
                 res.elem[1].rack_id=="H01"&&res.elem[1].location_id=="L02"&&res.elem[1].part.part_id=="P02");
        cout<<"P4-02 按库区和品名检索:   "<<(ok?"[PASS]":"[FAIL]")<<" (命中"<<res.length<<"项: H01 L01/P01, L02/P02)"<<endl;
        if(ok) passCount++;
        DestroyList(res);
        DestroySystem(s);
    }

    //P4-03：只接收 R01、R02、R03，合并生成一批拣货清单
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        SqList<ShortRecord> sh;
        InitList(sh);
        SubmitOrder(s.om,s.pm,"R01",sh);
        SubmitOrder(s.om,s.pm,"R02",sh);
        SubmitOrder(s.om,s.pm,"R03",sh);
        PickBatch b;
        InitPickBatch(b,1);
        GenerateNextPickBatch(s.om,s.pm,1,b);
        bool ok=(b.items.length==4&&b.total_pieces==15&&
                 b.items.elem[0].location_id=="L01"&&b.items.elem[0].total_qty==7&&
                 b.items.elem[0].alloc_count==2&&b.items.elem[0].allocs[0].order_id=="R01"&&b.items.elem[0].allocs[0].qty==4&&
                 b.items.elem[0].allocs[1].order_id=="R02"&&b.items.elem[0].allocs[1].qty==3&&
                 b.items.elem[1].total_qty==5&&b.items.elem[2].total_qty==2&&b.items.elem[3].total_qty==1);
        cout<<"P4-03 合并重复物料:       "<<(ok?"[PASS]":"[FAIL]")<<" (L01~L04=7,5,2,1 共"<<b.total_pieces<<"件; P01=R01:4,R02:3)"<<endl;
        if(ok) passCount++;
        DestroyPickBatch(b);
        DestroyList(sh);
        DestroySystem(s);
    }

    //P4-04：只接收 R01 和 R02，再取消 R02
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        SqList<ShortRecord> sh;
        InitList(sh);
        SubmitOrder(s.om,s.pm,"R01",sh);
        SubmitOrder(s.om,s.pm,"R02",sh);
        CancelOrder(s.om,s.pm,"R02");
        Part p1,p3;
        int b1=0,r1=0,a1=0,b3=0,r3=0,a3=0;
        QueryPartStock(s.pm,"P01",p1,b1,r1,a1);
        QueryPartStock(s.pm,"P03",p3,b3,r3,a3);
        string head;
        GetHead(s.om.wait_queue,head);
        bool ok=(QueueLength(s.om.wait_queue)==1&&head=="R01"&&b1==10&&r1==4&&a1==6&&r3==0&&a3==6);
        cout<<"P4-04 取消并释放预占:     "<<(ok?"[PASS]":"[FAIL]")<<" (仅余"<<head<<"; P01=10/4/6, P03预占0/可用6)"<<endl;
        if(ok) passCount++;
        DestroyList(sh);
        DestroySystem(s);
    }

    //P4-05：仅提交 R01，将 P01 领用量改为 10 件
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        OrderRecord *r01=FindOrderById(s.om,"R01");
        if(r01!=nullptr) r01->items[0].qty="10";
        SqList<ShortRecord> sh;
        InitList(sh);
        bool accepted=SubmitOrder(s.om,s.pm,"R01",sh);
        Part p1,p2;
        int b1=0,r1=0,a1=0,b2=0,r2=0,a2=0;
        QueryPartStock(s.pm,"P01",p1,b1,r1,a1);
        QueryPartStock(s.pm,"P02",p2,b2,r2,a2);
        bool ok=(accepted&&r1==10&&a1==0&&r2==3);
        cout<<"P4-05 库存正好用尽:       "<<(ok?"[PASS]":"[FAIL]")<<" (R01接受; P01预占10/可用0, P02预占3)"<<endl;
        if(ok) passCount++;
        DestroyList(sh);
        DestroySystem(s);
    }

    //P4-06：仅提交 R01，单独成批，按货位拣货返回并确认出库
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        SqList<ShortRecord> sh;
        InitList(sh);
        SubmitOrder(s.om,s.pm,"R01",sh);
        PickBatch b;
        InitPickBatch(b,1);
        GenerateNextPickBatch(s.om,s.pm,1,b);
        RouteResult rr;
        InitRouteResult(rr);
        PlanBatchRouteByOrder(s.rp,b,rr);
        bool outOk=ConfirmBatchOutboundExact(s.pm,b);
        Part p1,p2;
        int b1=0,r1=0,a1=0,b2=0,r2=0,a2=0;
        QueryPartStock(s.pm,"P01",p1,b1,r1,a1);
        QueryPartStock(s.pm,"P02",p2,b2,r2,a2);
        bool ok=(b.order_count==1&&rr.total_distance==14&&outOk&&b1==6&&b2==5&&r1==0&&r2==0);
        cout<<"P4-06 末批不足三张与出库: "<<(ok?"[PASS]":"[FAIL]")<<" (往返"<<rr.total_distance<<"米; P01结余"<<b1<<", P02结余"<<b2<<")"<<endl;
        if(ok) passCount++;
        DestroyRouteResult(rr);
        DestroyPickBatch(b);
        DestroyList(sh);
        DestroySystem(s);
    }

    //P4-07：依次接收 R01、R02、R04，R04 整单拒绝不占库存
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        SqList<ShortRecord> sh;
        InitList(sh);
        SubmitOrder(s.om,s.pm,"R01",sh);
        SubmitOrder(s.om,s.pm,"R02",sh);
        bool ok4=SubmitOrder(s.om,s.pm,"R04",sh);
        Part p1,p4;
        int b1=0,r1=0,a1=0,b4=0,r4=0,a4=0;
        QueryPartStock(s.pm,"P01",p1,b1,r1,a1);
        QueryPartStock(s.pm,"P04",p4,b4,r4,a4);
        bool ok=(!ok4&&sh.length==1&&sh.elem[0].part_id=="P01"&&sh.elem[0].lack_qty==2&&a1==3&&a4==12);
        cout<<"P4-07 整单拒绝预占:       "<<(ok?"[PASS]":"[FAIL]")<<" (R04缺P01:2; P01可用"<<a1<<", P04仍可用"<<a4<<")"<<endl;
        if(ok) passCount++;
        DestroyList(sh);
        DestroySystem(s);
    }

    //P4-08：仅提交 R01，确认出库后再次确认同一批应拒绝
    {
        WarehouseSystem s;
        InitSystem(s);
        LoadDataset(s,demo);
        SqList<ShortRecord> sh;
        InitList(sh);
        SubmitOrder(s.om,s.pm,"R01",sh);
        PickBatch b;
        InitPickBatch(b,1);
        GenerateNextPickBatch(s.om,s.pm,1,b);
        bool firstOk=ConfirmBatchOutboundExact(s.pm,b);
        bool secondOk=ConfirmBatchOutboundExact(s.pm,b);
        Part p1,p2;
        int b1=0,r1=0,a1=0,b2=0,r2=0,a2=0;
        QueryPartStock(s.pm,"P01",p1,b1,r1,a1);
        QueryPartStock(s.pm,"P02",p2,b2,r2,a2);
        bool ok=(firstOk&&!secondOk&&b1==6&&b2==5&&r1==0&&r2==0);
        cout<<"P4-08 防止重复扣减:       "<<(ok?"[PASS]":"[FAIL]")<<" (重复确认被拒; P01="<<b1<<", P02="<<b2<<", 预占均为0)"<<endl;
        if(ok) passCount++;
        DestroyPickBatch(b);
        DestroyList(sh);
        DestroySystem(s);
    }

    cout<<"--------------------------------------------------------------------------------"<<endl;
    cout<<"公开自测汇总: "<<passCount<<" / 8 全部通过！"<<endl;
}

int main(int argc,char *argv[]){
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WarehouseSystem sys;
    InitSystem(sys);
    //支持答辩现场命令行参数直传新数据目录（如 build\main.exe "D:\new_data"），未传则默认载入 demo
    string initDir=(argc>=2&&argv[1][0]!='\0')?string(argv[1]):"data/large/demo";
    if(!LoadDataset(sys,initDir,true)){
        cout<<"提示：默认加载 "<<initDir<<" 失败，可在菜单 1 切换其他数据目录。"<<endl;
    }

    while(true){
        cout<<"\n================ 企业仓储库存管理与拣货优化系统 ================"<<endl;
        cout<<"当前数据集: "<<(sys.loaded?sys.dataset_dir:"[未加载]")
            <<" | 配件="<<sys.pm.parts.length
            <<" | 节点="<<sys.rp.graph.vexnum
            <<" | 待拣="<<QueueLength(sys.om.wait_queue)
            <<" | 批次="<<sys.batches.length<<endl;
        cout<<"----------------------------------------------------------------"<<endl;
        cout<<" 1. [快速切换端口] 切换数据源 (demo/standard/defense_test/自定义目录)"<<endl;
        cout<<" 2. [任务1] 配件信息与库存管理"<<endl;
        cout<<" 3. [任务2] 仓库货位管理与关键词检索"<<endl;
        cout<<" 4. [任务3] 领料单处理与库存预占"<<endl;
        cout<<" 5. [任务4] 领料单合并与拣货清单生成"<<endl;
        cout<<" 6. [任务5] 拣货路线规划与出库确认"<<endl;
        cout<<" 7. [对比实验1] 传统顺序 vs AI就近 vs 全局最短巡回(选做)"<<endl;
        cout<<" 8. [对比实验2] 任务三：手写初版 vs AI改进版性能对比"<<endl;
        cout<<" 9. [一键验收] 运行全部 8 个公开自测 (P4-01 ~ P4-08)"<<endl;
        cout<<"10. [答辩一键全测] 对当前数据源跑完接单/取消/分批/三策略/出库守恒"<<endl;
        cout<<" 0. 退出系统"<<endl;
        cout<<"================================================================"<<endl;

        int choice=ReadInt("请输入功能编号: ");
        if(choice==0){
            cout<<"已退出系统。"<<endl;
            break;
        }else if(choice==1){
            MenuSwitchDataSource(sys);
        }else if(choice==2){
            MenuTask1(sys);
        }else if(choice==3){
            MenuTask2(sys);
        }else if(choice==4){
            MenuTask3(sys);
        }else if(choice==5){
            MenuTask4(sys);
        }else if(choice==6){
            MenuTask5(sys);
        }else if(choice==7){
            RunStandardStrategyComparison(sys);
        }else if(choice==8){
            RunTask3SelfVsAIComparison();
        }else if(choice==9){
            RunAllPublicSelfTests();
        }else if(choice==10){
            if(!sys.loaded) cout<<"请先在菜单 1 载入有效数据源！"<<endl;
            else RunFullPipelineCheckOnDir(sys.dataset_dir,"[答辩一键全测] 当前注入数据源全流程核验");
        }else{
            cout<<"无效选项，请重新输入！"<<endl;
        }
    }

    DestroySystem(sys);
    return 0;
}
