//任务五：拣货路线规划、出库确认与策略对比
#include"service/RoutePlanner.h"
#include<fstream>
#include<iostream>
#include<sstream>
using namespace std;

//将一段节点下标路径追加到完整路线中，并累加该段通道重复通行次数
static void AppendSegmentPath(const AMGraph &G,const SqList<int> &segPath,SqList<string> &fullPath,int edgePass[][MVNum],int &repeatCount){
    if(segPath.length<=0) return;

    int startPos=(fullPath.length==0)?0:1;
    for(int i=startPos;i<segPath.length;i++){
        ListPushBack(fullPath,G.vexs[segPath.elem[i]]);
    }

    //统计同一双向通道重复通行次数：首次经过不计，此后每次计1次
    for(int i=0;i+1<segPath.length;i++){
        int u=segPath.elem[i];
        int v=segPath.elem[i+1];
        int a=(u<v)?u:v;
        int b=(u<v)?v:u;
        if(edgePass[a][b]>=1) repeatCount++;
        edgePass[a][b]++;
    }
}

static string TrimRouteCsvField(string s){
    if(s.size()>=3&&(unsigned char)s[0]==0xEF&&(unsigned char)s[1]==0xBB&&(unsigned char)s[2]==0xBF){
        s.erase(0,3);
    }
    size_t l=0,r=s.size();
    while(l<r&&(s[l]==' '||s[l]=='\t'||s[l]=='\r'||s[l]=='\n')) l++;
    while(r>l&&(s[r-1]==' '||s[r-1]=='\t'||s[r-1]=='\r'||s[r-1]=='\n')) r--;
    return s.substr(l,r-l);
}

//从aisles.csv读取所有双向通道并加边到无向网中
static bool LoadAislesOnly(RoutePlanner &rp,const string &aislesPath){
    ifstream fin(aislesPath);
    if(!fin.is_open()) return false;

    string line;
    if(!getline(fin,line)) return false; //跳过表头
    while(getline(fin,line)){
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        if(line.empty()) continue;

        stringstream ss(line);
        string fromId,toId,lenStr;
        if(!getline(ss,fromId,',')) continue;
        if(!getline(ss,toId,',')) continue;
        if(!getline(ss,lenStr,',')) continue;
        fromId=TrimRouteCsvField(fromId);
        toId=TrimRouteCsvField(toId);
        lenStr=TrimRouteCsvField(lenStr);

        int len=0;
        try{
            len=stoi(lenStr);
        }catch(...){
            continue;
        }
        if(len<=0) continue;
        AddEdge(rp.graph,fromId,toId,len);
    }
    return true;
}

void InitRoutePlanner(RoutePlanner &rp,const string &gateId){
    InitGraph(rp.graph);
    rp.gate_id=gateId;
}

void ClearRoutePlanner(RoutePlanner &rp){
    InitGraph(rp.graph);
}

void InitRouteResult(RouteResult &res){
    res.batch_id=0;
    res.strategy_name="";
    InitList(res.visit_locations);
    InitList(res.full_path);
    res.total_distance=0;
    res.repeat_count=0;
    res.reachable=false;
}

void DestroyRouteResult(RouteResult &res){
    DestroyList(res.visit_locations);
    DestroyList(res.full_path);
    res.total_distance=0;
    res.repeat_count=0;
    res.reachable=false;
}

//从nodes.csv和aisles.csv建立仓库通道带权无向图
bool LoadGraphFromCSV(RoutePlanner &rp,const string &nodesPath,const string &aislesPath){
    ifstream fNodes(nodesPath);
    if(!fNodes.is_open()) return false;

    ClearRoutePlanner(rp);
    string line;
    if(!getline(fNodes,line)) return false; //跳过表头
    while(getline(fNodes,line)){
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        if(line.empty()) continue;

        stringstream ss(line);
        string nodeId,kind;
        if(!getline(ss,nodeId,',')) continue;
        if(!getline(ss,kind,',')) continue;

        AddVex(rp.graph,nodeId);
        if(kind=="出库口") rp.gate_id=nodeId;
    }
    return LoadAislesOnly(rp,aislesPath);
}

//复用LocationManager已读入的节点表+aisles.csv建图
bool LoadGraphWithNodes(RoutePlanner &rp,const LocationManager &lm,const string &aislesPath){
    ClearRoutePlanner(rp);
    for(int i=0;i<lm.nodes.length;i++){
        AddVex(rp.graph,lm.nodes.elem[i].node_id);
        if(lm.nodes.elem[i].kind=="出库口") rp.gate_id=lm.nodes.elem[i].node_id;
    }
    return LoadAislesOnly(rp,aislesPath);
}

//传统规则：按拣货清单货位编号升序依次拣货并返回出库口
bool PlanBatchRouteByOrder(const RoutePlanner &rp,const PickBatch &batch,RouteResult &outRes){
    ClearList(outRes.visit_locations);
    ClearList(outRes.full_path);
    outRes.batch_id=batch.batch_id;
    outRes.strategy_name="按货位编号顺序";
    outRes.total_distance=0;
    outRes.repeat_count=0;
    outRes.reachable=false;

    int gateIdx=LocateVex(rp.graph,rp.gate_id);
    if(gateIdx==-1) return false;

    if(batch.items.length==0){
        ListPushBack(outRes.full_path,rp.gate_id);
        outRes.reachable=true;
        return true;
    }

    int edgePass[MVNum][MVNum]={};
    int D[MVNum],Path[MVNum];
    SqList<int> segPath;
    InitList(segPath);
    int curIdx=gateIdx;

    //1.依次前往清单中的每个货位
    for(int i=0;i<batch.items.length;i++){
        const string &targetLoc=batch.items.elem[i].location_id;
        int nextIdx=LocateVex(rp.graph,targetLoc);
        if(nextIdx==-1){
            DestroyList(segPath);
            return false;
        }
        ListPushBack(outRes.visit_locations,targetLoc);
        ShortestPath_DIJ(rp.graph,curIdx,D,Path);
        if(D[nextIdx]>=INF_DIST||!GetPathByStack(curIdx,nextIdx,Path,segPath)){
            DestroyList(segPath);
            return false;
        }
        outRes.total_distance+=D[nextIdx];
        AppendSegmentPath(rp.graph,segPath,outRes.full_path,edgePass,outRes.repeat_count);
        curIdx=nextIdx;
    }

    //2.从最后一个货位返回出库口
    ShortestPath_DIJ(rp.graph,curIdx,D,Path);
    if(D[gateIdx]>=INF_DIST||!GetPathByStack(curIdx,gateIdx,Path,segPath)){
        DestroyList(segPath);
        return false;
    }
    outRes.total_distance+=D[gateIdx];
    AppendSegmentPath(rp.graph,segPath,outRes.full_path,edgePass,outRes.repeat_count);

    DestroyList(segPath);
    outRes.reachable=true;
    return true;
}

//AI增强规则：每次就近选择下一个未访问货位（等距优先货位编号小者），最后返回出库口
bool PlanBatchRouteNearest(const RoutePlanner &rp,const PickBatch &batch,RouteResult &outRes){
    ClearList(outRes.visit_locations);
    ClearList(outRes.full_path);
    outRes.batch_id=batch.batch_id;
    outRes.strategy_name="AI就近选择下一货位";
    outRes.total_distance=0;
    outRes.repeat_count=0;
    outRes.reachable=false;

    int gateIdx=LocateVex(rp.graph,rp.gate_id);
    if(gateIdx==-1) return false;

    int k=batch.items.length;
    if(k>MVNum) return false;
    if(k==0){
        ListPushBack(outRes.full_path,rp.gate_id);
        outRes.reachable=true;
        return true;
    }

    int targetVex[MVNum];
    bool visitedLoc[MVNum]={};
    for(int i=0;i<k;i++){
        targetVex[i]=LocateVex(rp.graph,batch.items.elem[i].location_id);
        if(targetVex[i]==-1) return false;
        visitedLoc[i]=false;
    }

    int edgePass[MVNum][MVNum]={};
    int D[MVNum],Path[MVNum];
    SqList<int> segPath;
    InitList(segPath);
    int curIdx=gateIdx;

    //1.贪心循环k轮：每轮选距离当前位置最近的未访问货位
    for(int step=0;step<k;step++){
        ShortestPath_DIJ(rp.graph,curIdx,D,Path);
        int bestPos=-1;
        int bestDist=INF_DIST;
        for(int i=0;i<k;i++){
            if(visitedLoc[i]) continue;
            int d=D[targetVex[i]];
            if(d>=INF_DIST) continue;
            if(d<bestDist||(d==bestDist&&bestPos!=-1&&batch.items.elem[i].location_id<batch.items.elem[bestPos].location_id)){
                bestDist=d;
                bestPos=i;
            }
        }
        if(bestPos==-1){
            DestroyList(segPath);
            return false;
        }
        int nextIdx=targetVex[bestPos];
        visitedLoc[bestPos]=true;
        ListPushBack(outRes.visit_locations,batch.items.elem[bestPos].location_id);
        if(!GetPathByStack(curIdx,nextIdx,Path,segPath)){
            DestroyList(segPath);
            return false;
        }
        outRes.total_distance+=bestDist;
        AppendSegmentPath(rp.graph,segPath,outRes.full_path,edgePass,outRes.repeat_count);
        curIdx=nextIdx;
    }

    //2.返回出库口
    ShortestPath_DIJ(rp.graph,curIdx,D,Path);
    if(D[gateIdx]>=INF_DIST||!GetPathByStack(curIdx,gateIdx,Path,segPath)){
        DestroyList(segPath);
        return false;
    }
    outRes.total_distance+=D[gateIdx];
    AppendSegmentPath(rp.graph,segPath,outRes.full_path,edgePass,outRes.repeat_count);

    DestroyList(segPath);
    outRes.reachable=true;
    return true;
}

//选做扩展：全局最短巡回路线求解（Floyd全源最短路 + 状态压缩DP Held-Karp精确求解）
bool PlanBatchRouteOptimal(const RoutePlanner &rp,const PickBatch &batch,RouteResult &outRes){
    ClearList(outRes.visit_locations);
    ClearList(outRes.full_path);
    outRes.batch_id=batch.batch_id;
    outRes.strategy_name="全局最短巡回(状压DP)";
    outRes.total_distance=0;
    outRes.repeat_count=0;
    outRes.reachable=false;

    int gateIdx=LocateVex(rp.graph,rp.gate_id);
    if(gateIdx==-1) return false;

    int k=batch.items.length;
    if(k>MVNum) return false;
    if(k==0){
        ListPushBack(outRes.full_path,rp.gate_id);
        outRes.reachable=true;
        return true;
    }

    int targetVex[MVNum];
    for(int i=0;i<k;i++){
        targetVex[i]=LocateVex(rp.graph,batch.items.elem[i].location_id);
        if(targetVex[i]==-1) return false;
    }

    //1.调用Floyd求全源最短路径距离矩阵
    int distMat[MVNum][MVNum];
    ShortestPath_Floyd(rp.graph,distMat);

    //2.当待拣货位数 k<=18 时，用Held-Karp状态压缩DP求数学精确全局最优顺序
    int optOrder[MVNum];
    const int MAX_TSP_K=18;
    if(k<=MAX_TSP_K){
        int totalMasks=1<<k;
        int *dp=new int[totalMasks*k];
        int *parent=new int[totalMasks*k];
        for(int i=0;i<totalMasks*k;i++){
            dp[i]=INF_DIST;
            parent[i]=-1;
        }

        //初始化：从出库口直接前往每个单货位
        for(int i=0;i<k;i++){
            int d=distMat[gateIdx][targetVex[i]];
            if(d<INF_DIST){
                dp[(1<<i)*k+i]=d;
                parent[(1<<i)*k+i]=-1;
            }
        }

        //状态转移：dp[mask][last] -> dp[mask|(1<<nxt)][nxt]
        for(int mask=1;mask<totalMasks;mask++){
            for(int last=0;last<k;last++){
                if((mask&(1<<last))==0) continue;
                int curDist=dp[mask*k+last];
                if(curDist>=INF_DIST) continue;
                for(int nxt=0;nxt<k;nxt++){
                    if((mask&(1<<nxt))!=0) continue;
                    int stepD=distMat[targetVex[last]][targetVex[nxt]];
                    if(stepD>=INF_DIST) continue;
                    int nextMask=mask|(1<<nxt);
                    int cand=curDist+stepD;
                    if(cand<dp[nextMask*k+nxt]){
                        dp[nextMask*k+nxt]=cand;
                        parent[nextMask*k+nxt]=last;
                    }
                }
            }
        }

        //加上从最后一个货位返回出库口的距离，确定全局最优终点
        int fullMask=totalMasks-1;
        int bestTotal=INF_DIST;
        int bestLast=-1;
        for(int last=0;last<k;last++){
            int dEnd=dp[fullMask*k+last];
            int dBack=distMat[targetVex[last]][gateIdx];
            if(dEnd<INF_DIST&&dBack<INF_DIST&&dEnd+dBack<bestTotal){
                bestTotal=dEnd+dBack;
                bestLast=last;
            }
        }

        if(bestLast==-1){
            delete[] dp;
            delete[] parent;
            return false;
        }

        //用链栈逆向回溯最优货位访问序列
        LinkStack<int> orderStack;
        InitStack(orderStack);
        int curMask=fullMask;
        int curLast=bestLast;
        while(curLast!=-1){
            Push(orderStack,curLast);
            int prevLast=parent[curMask*k+curLast];
            curMask^=(1<<curLast);
            curLast=prevLast;
        }
        int pos=0,idx=0;
        while(Pop(orderStack,idx)){
            optOrder[pos++]=idx;
        }

        delete[] dp;
        delete[] parent;
    }else{
        //货位数>18时的防爆兜底：先构造贪心初解再执行2-opt区间翻转局部寻优
        bool used[MVNum]={};
        int curV=gateIdx;
        for(int step=0;step<k;step++){
            int bestI=-1,bestD=INF_DIST;
            for(int i=0;i<k;i++){
                if(!used[i]&&distMat[curV][targetVex[i]]<bestD){
                    bestD=distMat[curV][targetVex[i]];
                    bestI=i;
                }
            }
            if(bestI==-1) return false;
            used[bestI]=true;
            optOrder[step]=bestI;
            curV=targetVex[bestI];
        }
        bool improved=true;
        while(improved){
            improved=false;
            for(int i=0;i<k-1;i++){
                for(int j=i+1;j<k;j++){
                    int prevV=(i==0)?gateIdx:targetVex[optOrder[i-1]];
                    int nextV=(j==k-1)?gateIdx:targetVex[optOrder[j+1]];
                    int oldCost=distMat[prevV][targetVex[optOrder[i]]]+distMat[targetVex[optOrder[j]]][nextV];
                    int newCost=distMat[prevV][targetVex[optOrder[j]]]+distMat[targetVex[optOrder[i]]][nextV];
                    if(newCost<oldCost){
                        for(int l=i,r=j;l<r;l++,r--){
                            int t=optOrder[l];
                            optOrder[l]=optOrder[r];
                            optOrder[r]=t;
                        }
                        improved=true;
                    }
                }
            }
        }
    }

    //3.按求出的全局最优货位顺序，逐段用Dijkstra+链栈拼接完整路径并统计重复通行次数
    int edgePass[MVNum][MVNum]={};
    int D[MVNum],Path[MVNum];
    SqList<int> segPath;
    InitList(segPath);
    int curIdx=gateIdx;

    for(int step=0;step<k;step++){
        int itemIdx=optOrder[step];
        int nextIdx=targetVex[itemIdx];
        ListPushBack(outRes.visit_locations,batch.items.elem[itemIdx].location_id);
        ShortestPath_DIJ(rp.graph,curIdx,D,Path);
        if(D[nextIdx]>=INF_DIST||!GetPathByStack(curIdx,nextIdx,Path,segPath)){
            DestroyList(segPath);
            return false;
        }
        outRes.total_distance+=D[nextIdx];
        AppendSegmentPath(rp.graph,segPath,outRes.full_path,edgePass,outRes.repeat_count);
        curIdx=nextIdx;
    }

    //4.返回出库口
    ShortestPath_DIJ(rp.graph,curIdx,D,Path);
    if(D[gateIdx]>=INF_DIST||!GetPathByStack(curIdx,gateIdx,Path,segPath)){
        DestroyList(segPath);
        return false;
    }
    outRes.total_distance+=D[gateIdx];
    AppendSegmentPath(rp.graph,segPath,outRes.full_path,edgePass,outRes.repeat_count);

    DestroyList(segPath);
    outRes.reachable=true;
    return true;
}

//对比两种策略在相同分批与布局下的往返总距离与通道重复通行次数
void CompareStrategies(const RoutePlanner &rp,const SqList<PickBatch> &batches,StrategySummary &orderSummary,StrategySummary &nearestSummary,bool printDetail){
    orderSummary={"按货位编号顺序",batches.length,0,0};
    nearestSummary={"AI就近选择下一货位",batches.length,0,0};

    RouteResult rOrder,rNearest;
    InitRouteResult(rOrder);
    InitRouteResult(rNearest);
    for(int i=0;i<batches.length;i++){
        bool ok1=PlanBatchRouteByOrder(rp,batches.elem[i],rOrder);
        if(ok1){
            orderSummary.total_distance+=rOrder.total_distance;
            orderSummary.total_repeats+=rOrder.repeat_count;
        }
        bool ok2=PlanBatchRouteNearest(rp,batches.elem[i],rNearest);
        if(ok2){
            nearestSummary.total_distance+=rNearest.total_distance;
            nearestSummary.total_repeats+=rNearest.repeat_count;
        }
        if(printDetail){
            cout<<"批次 #"<<batches.elem[i].batch_id<<" | 货位顺序: ";
            if(ok1) cout<<"距离="<<rOrder.total_distance<<"m, 重复="<<rOrder.repeat_count<<"次";
            else cout<<"[规划失败/不可达]";
            cout<<" | 就近策略: ";
            if(ok2) cout<<"距离="<<rNearest.total_distance<<"m, 重复="<<rNearest.repeat_count<<"次";
            else cout<<"[规划失败/不可达]";
            cout<<endl;
        }
    }
    DestroyRouteResult(rOrder);
    DestroyRouteResult(rNearest);
}

//三策略同台对比：传统货位顺序 vs AI就近贪心 vs 选做全局最短巡回(状压DP)
void CompareThreeStrategies(const RoutePlanner &rp,const SqList<PickBatch> &batches,StrategySummary &orderSummary,StrategySummary &nearestSummary,StrategySummary &optimalSummary,bool printDetail){
    orderSummary={"按货位编号顺序",batches.length,0,0};
    nearestSummary={"AI就近选择下一货位",batches.length,0,0};
    optimalSummary={"全局最短巡回(状压DP)",batches.length,0,0};

    RouteResult rOrder,rNearest,rOptimal;
    InitRouteResult(rOrder);
    InitRouteResult(rNearest);
    InitRouteResult(rOptimal);
    for(int i=0;i<batches.length;i++){
        bool ok1=PlanBatchRouteByOrder(rp,batches.elem[i],rOrder);
        if(ok1){
            orderSummary.total_distance+=rOrder.total_distance;
            orderSummary.total_repeats+=rOrder.repeat_count;
        }
        bool ok2=PlanBatchRouteNearest(rp,batches.elem[i],rNearest);
        if(ok2){
            nearestSummary.total_distance+=rNearest.total_distance;
            nearestSummary.total_repeats+=rNearest.repeat_count;
        }
        bool ok3=PlanBatchRouteOptimal(rp,batches.elem[i],rOptimal);
        if(ok3){
            optimalSummary.total_distance+=rOptimal.total_distance;
            optimalSummary.total_repeats+=rOptimal.repeat_count;
        }
        if(printDetail){
            cout<<"批次 #"<<batches.elem[i].batch_id<<"(货位="<<batches.elem[i].items.length<<"个) | 货位顺序: ";
            if(ok1) cout<<rOrder.total_distance<<"m/"<<rOrder.repeat_count<<"次";
            else cout<<"[不可达]";
            cout<<" | 就近贪心: ";
            if(ok2) cout<<rNearest.total_distance<<"m/"<<rNearest.repeat_count<<"次";
            else cout<<"[不可达]";
            cout<<" | 全局最优: ";
            if(ok3) cout<<rOptimal.total_distance<<"m/"<<rOptimal.repeat_count<<"次";
            else cout<<"[不可达]";
            cout<<endl;
        }
    }
    DestroyRouteResult(rOrder);
    DestroyRouteResult(rNearest);
    DestroyRouteResult(rOptimal);
}

//核对实拣数量与清单一致后确认出库，同步扣减账面库存和预占数量（防重复扣减）
bool ConfirmBatchOutbound(PartManager &pm,PickBatch &batch,const int actualQtys[],int actualCount){
    if(batch.confirmed) return false;
    if(actualCount!=batch.items.length||batch.items.length>MVNum) return false;

    int partIdxArr[MVNum];
    for(int i=0;i<batch.items.length;i++){
        int need=batch.items.elem[i].total_qty;
        if(actualQtys[i]!=need) return false;
        int idx=FindPartIndexById(pm,batch.items.elem[i].part_id);
        if(idx==-1||pm.book_stock[idx]<need||pm.reserved_stock[idx]<need) return false;
        partIdxArr[i]=idx;
    }

    for(int i=0;i<batch.items.length;i++){
        ConfirmOutbound(pm,partIdxArr[i],batch.items.elem[i].total_qty);
    }
    batch.confirmed=true;
    return true;
}

//按清单足量拣货并确认出库
bool ConfirmBatchOutboundExact(PartManager &pm,PickBatch &batch){
    if(batch.confirmed) return false;
    int *qtys=new int[batch.items.length>0?batch.items.length:1];
    for(int i=0;i<batch.items.length;i++){
        qtys[i]=batch.items.elem[i].total_qty;
    }
    bool ok=ConfirmBatchOutbound(pm,batch,qtys,batch.items.length);
    delete[] qtys;
    return ok;
}

//打印单批完整路线与统计
void PrintRouteResult(const RouteResult &res){
    cout<<"["<<res.strategy_name<<"] 批次 #"<<res.batch_id<<" | 往返距离="<<res.total_distance<<"米 | 重复通行="<<res.repeat_count<<"次"<<endl;
    cout<<"  拣货顺序: ";
    for(int i=0;i<res.visit_locations.length;i++){
        if(i>0) cout<<" -> ";
        cout<<res.visit_locations.elem[i];
    }
    cout<<endl<<"  完整路线: ";
    for(int i=0;i<res.full_path.length;i++){
        if(i>0) cout<<" -> ";
        cout<<res.full_path.elem[i];
    }
    cout<<endl;
}
