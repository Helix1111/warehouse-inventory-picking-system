//大规模数据算法性能对比实验：配件货位查询（顺序查找 vs 哈希查找）
#define WIN32_LEAN_AND_MEAN
#include<windows.h>
#include<chrono>
#include<cstdint>
#include<fstream>
#include<iomanip>
#include<iostream>
#include<sstream>
#include<string>
#include"ds/SeqList.h"
#include"ds/Search.h"
#include"ds/HashTable.h"
#include"ds/Sort.h"
using namespace std;

//精简配件记录（仅保留实验所需字段）
struct BenchItem{
    string part_id; //配件编码
    string location_id; //固定货位编号
};

//精简领料明细记录
struct BenchLine{
    string part_id; //配件编码
    int qty; //需求数量
};

//单轮计时结果
struct RoundTiming{
    double prep_ms; //预处理耗时（毫秒）
    double core_ms; //核心操作耗时（毫秒）
    double total_ms; //本轮总耗时（毫秒）
};

//去掉编号字母前缀，解析数字部分为64位整数
static long long ParseLocationNumber(const string &locId){
    long long val=0;
    for(size_t i=0;i<locId.size();i++){
        char c=locId[i];
        if(c>='0'&&c<='9'){
            val=val*10+(c-'0');
        }
    }
    return val;
}

//读取large/items.csv全部10000种配件
static bool LoadBenchItems(const string &filepath,SqList<BenchItem> &items){
    ifstream fin(filepath);
    if(!fin.is_open()) return false;
    ClearList(items);
    string line;
    if(!getline(fin,line)) return false; //跳过表头
    while(getline(fin,line)){
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        if(line.empty()) continue;
        stringstream ss(line);
        string pid,name,spec,locId;
        if(!getline(ss,pid,',')) continue;
        if(!getline(ss,name,',')) continue;
        if(!getline(ss,spec,',')) continue;
        if(!getline(ss,locId,',')) continue;
        ListPushBack(items,BenchItem{pid,locId});
    }
    return true;
}

//读取large/lines.csv前maxRows条明细
static bool LoadBenchLines(const string &filepath,SqList<BenchLine> &linesList,int maxRows){
    ifstream fin(filepath);
    if(!fin.is_open()) return false;
    ClearList(linesList);
    string line;
    if(!getline(fin,line)) return false; //跳过表头
    while(linesList.length<maxRows&&getline(fin,line)){
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        if(line.empty()) continue;
        stringstream ss(line);
        string oid,pid,qtyStr;
        if(!getline(ss,oid,',')) continue;
        if(!getline(ss,pid,',')) continue;
        if(!getline(ss,qtyStr,',')) continue;
        ListPushBack(linesList,BenchLine{pid,stoi(qtyStr)});
    }
    return true;
}

//方案一：在无序顺序表中顺序查找（预处理为0，核心操作逐条查找）
static RoundTiming RunSeqLookup(const SqList<BenchItem> &items,const SqList<BenchLine> &linesList,int lineCount,string outLocs[]){
    RoundTiming rt={0.0,0.0,0.0};
    auto t0=chrono::steady_clock::now();
    for(int i=0;i<lineCount;i++){
        int idx=Search_Seq(items,linesList.elem[i].part_id,[](const BenchItem &it)->const string &{
            return it.part_id;
        });
        outLocs[i]=(idx!=-1)?items.elem[idx].location_id:"";
    }
    auto t1=chrono::steady_clock::now();
    rt.prep_ms=0.0;
    rt.core_ms=chrono::duration<double,milli>(t1-t0).count();
    rt.total_ms=rt.prep_ms+rt.core_ms;
    return rt;
}

//方案二：哈希查找（每轮重新建表并分开记录预处理时间与核心查询时间）
static RoundTiming RunHashLookup(const SqList<BenchItem> &items,const SqList<BenchLine> &linesList,int lineCount,string outLocs[],int hashCap=20011){
    RoundTiming rt={0.0,0.0,0.0};

    //预处理：初始化并建立哈希索引表
    auto p0=chrono::steady_clock::now();
    HashTable<string> ht;
    InitHash(ht,hashCap);
    for(int i=0;i<items.length;i++){
        InsertHash(ht,items.elem[i].part_id,items.elem[i].location_id);
    }
    auto p1=chrono::steady_clock::now();

    //核心操作：逐条按part_id查询货位编号
    auto c0=chrono::steady_clock::now();
    for(int i=0;i<lineCount;i++){
        string loc;
        if(SearchHash(ht,linesList.elem[i].part_id,loc)){
            outLocs[i]=loc;
        }else{
            outLocs[i]="";
        }
    }
    auto c1=chrono::steady_clock::now();

    DestroyHash(ht); //销毁不计入操作时间
    rt.prep_ms=chrono::duration<double,milli>(p1-p0).count();
    rt.core_ms=chrono::duration<double,milli>(c1-c0).count();
    rt.total_ms=rt.prep_ms+rt.core_ms;
    return rt;
}

//计算N轮耗时的中位数（使用自主实现的QuickSort）
static double MedianN(const double arr[],int n){
    double tmp[16];
    for(int i=0;i<n;i++) tmp[i]=arr[i];
    QuickSort(tmp,n);
    return tmp[n/2];
}

int main(int argc,char *argv[]){
    SetConsoleOutputCP(CP_UTF8);

    string baseDir="data/large/large";
    string outCsvPath="benchmark/benchmark_results.csv";
    bool useOfficialChecksums=true;
    int testRounds=5;

    for(int i=1;i<argc;i++){
        string arg=argv[i];
        if(arg=="--rounds"&&i+1<argc){
            int r=stoi(argv[++i]);
            if(r>=1&&r<=15) testRounds=r;
        }else if(arg=="--out"&&i+1<argc){
            outCsvPath=argv[++i];
        }else if(arg[0]!='-'){
            baseDir=arg;
            useOfficialChecksums=false;
            if(outCsvPath=="benchmark/benchmark_results.csv"){
                outCsvPath="benchmark/benchmark_results_custom.csv";
            }
        }
    }

    if(useOfficialChecksums){
        ifstream probe(baseDir+"/items.csv");
        if(!probe.is_open()){
            baseDir="data/benchmark_large";
            useOfficialChecksums=false;
        }
    }
    const string itemsPath=baseDir+"/items.csv";
    const string linesPath=baseDir+"/lines.csv";
    const string envRemark="C++17 g++ -O2; HashTable(线性探测,m=20011)";

    cout<<"正在载入大规模测试数据("<<baseDir<<"，不计入实验耗时)..."<<endl;
    SqList<BenchItem> items;
    InitList(items,10000);
    if(!LoadBenchItems(itemsPath,items)){
        cout<<"读取 "<<itemsPath<<" 失败！请先编译并运行 build/generate_benchmark_data.exe 生成压测数据。"<<endl;
        DestroyList(items);
        return 1;
    }

    const int maxLoadLines=1000000;
    SqList<BenchLine> allLines;
    InitList(allLines,500000);
    if(!LoadBenchLines(linesPath,allLines,maxLoadLines)){
        cout<<"读取 "<<linesPath<<" 失败！"<<endl;
        DestroyList(items);
        DestroyList(allLines);
        return 1;
    }
    cout<<"载入完成：配件数="<<items.length<<"，明细数="<<allLines.length<<"，每档交替轮数="<<testRounds<<endl<<endl;

    //最多支持四档规模（5千 / 5万 / 50万 / 100万），按实际载入行数自动激活
    const int orderScales[4]={1000,10000,100000,200000};
    const int lineScales[4]={5000,50000,500000,1000000};
    long long expectedQtySum[4]={52234LL,525111LL,5255019LL,0LL};
    long long expectedChecksum[4]={258465087LL,2627504159LL,26226354605LL,0LL};
    bool scaleHasChecksum[4]={useOfficialChecksums,useOfficialChecksums,useOfficialChecksums,false};

    if(!useOfficialChecksums){
        ifstream fchk(baseDir+"/expected_checksums.csv");
        if(fchk.is_open()){
            string chkLine;
            getline(fchk,chkLine); //跳过表头
            while(getline(fchk,chkLine)){
                if(!chkLine.empty()&&chkLine.back()=='\r') chkLine.pop_back();
                if(chkLine.empty()) continue;
                stringstream css(chkLine);
                string sLines,sQty,sSum;
                if(!getline(css,sLines,',')||!getline(css,sQty,',')||!getline(css,sSum,',')) continue;
                try{
                    long long ln=stoll(sLines),qs=stoll(sQty),cs=stoll(sSum);
                    for(int s=0;s<4;s++){
                        if(ln==lineScales[s]){
                            expectedQtySum[s]=qs;
                            expectedChecksum[s]=cs;
                            scaleHasChecksum[s]=true;
                        }
                    }
                }catch(...){}
            }
        }
    }

    int activeScales=0;
    for(int s=0;s<4;s++){
        if(allLines.length>=lineScales[s]) activeScales=s+1;
    }

    string *seqLocs=new string[allLines.length>0?allLines.length:1];
    string *hashLocs=new string[allLines.length>0?allLines.length:1];

    ofstream fout(outCsvPath);
    fout<<"项目,领料单数,方案（可改）,轮次,预处理（毫秒）,核心操作（毫秒）,本轮总时间（毫秒）,核对是否通过,备注\n";
    fout<<fixed<<setprecision(4);

    cout<<fixed<<setprecision(4);
    cout<<"=================================================================================================="<<endl;
    cout<<"规模(单/明细)   | 方案     | 预处理中位数(ms) | 核心中位数(ms) | 总时间中位数(ms) | 核对结果"<<endl;
    cout<<"--------------------------------------------------------------------------------------------------"<<endl;

    for(int s=0;s<activeScales;s++){
        int ordersN=orderScales[s];
        int linesN=lineScales[s];

        //1.先进行1轮预热并逐条核对两种方案完整结果与标准校验值
        RunSeqLookup(items,allLines,linesN,seqLocs);
        RunHashLookup(items,allLines,linesN,hashLocs);

        bool allMatch=true;
        int hitCount=0;
        long long qtySum=0;
        long long checksum=0;
        for(int i=0;i<linesN;i++){
            if(seqLocs[i]!=hashLocs[i]||seqLocs[i].empty()){
                allMatch=false;
                break;
            }
            hitCount++;
            long long q=allLines.elem[i].qty;
            qtySum+=q;
            checksum+=ParseLocationNumber(seqLocs[i])*q;
        }
        bool verifyPass=allMatch&&(hitCount==linesN)&&(!scaleHasChecksum[s]||(qtySum==expectedQtySum[s]&&checksum==expectedChecksum[s]));

        //2.交替运行两种方案各 testRounds 轮，分开记录预处理与核心时间
        RoundTiming seqRounds[16];
        RoundTiming hashRounds[16];
        double seqPrep[16],seqCore[16],seqTotal[16];
        double hashPrep[16],hashCore[16],hashTotal[16];

        for(int r=0;r<testRounds;r++){
            seqRounds[r]=RunSeqLookup(items,allLines,linesN,seqLocs);
            hashRounds[r]=RunHashLookup(items,allLines,linesN,hashLocs);

            seqPrep[r]=seqRounds[r].prep_ms;
            seqCore[r]=seqRounds[r].core_ms;
            seqTotal[r]=seqRounds[r].total_ms;

            hashPrep[r]=hashRounds[r].prep_ms;
            hashCore[r]=hashRounds[r].core_ms;
            hashTotal[r]=hashRounds[r].total_ms;
        }

        //3.按性能实验记录.csv格式写出全部轮次原始数据
        string passStr=verifyPass?"是":"否";
        for(int r=0;r<testRounds;r++){
            fout<<"仓储拣货,"<<ordersN<<",顺序查找,"<<(r+1)<<","
                <<seqRounds[r].prep_ms<<","<<seqRounds[r].core_ms<<","<<seqRounds[r].total_ms<<","
                <<passStr<<","<<envRemark<<"\n";
        }
        for(int r=0;r<testRounds;r++){
            fout<<"仓储拣货,"<<ordersN<<",哈希查找,"<<(r+1)<<","
                <<hashRounds[r].prep_ms<<","<<hashRounds[r].core_ms<<","<<hashRounds[r].total_ms<<","
                <<passStr<<","<<envRemark<<"\n";
        }

        //4.汇总打印中位数与加速比
        double medSeqPrep=MedianN(seqPrep,testRounds),medSeqCore=MedianN(seqCore,testRounds),medSeqTotal=MedianN(seqTotal,testRounds);
        double medHashPrep=MedianN(hashPrep,testRounds),medHashCore=MedianN(hashCore,testRounds),medHashTotal=MedianN(hashTotal,testRounds);

        cout<<setw(7)<<ordersN<<"/"<<setw(7)<<linesN<<" | 顺序查找 | "
            <<setw(16)<<medSeqPrep<<" | "<<setw(14)<<medSeqCore<<" | "<<setw(16)<<medSeqTotal
            <<" | "<<(verifyPass?"通过":"失败")<<" (校验值="<<checksum<<")"<<endl;
        cout<<setw(7)<<ordersN<<"/"<<setw(7)<<linesN<<" | 哈希查找 | "
            <<setw(16)<<medHashPrep<<" | "<<setw(14)<<medHashCore<<" | "<<setw(16)<<medHashTotal
            <<" | 核心加速 "<<setprecision(1)<<(medSeqCore/medHashCore)<<"x / 总时间加速 "<<(medSeqTotal/medHashTotal)<<"x"<<setprecision(4)<<endl;
        cout<<"--------------------------------------------------------------------------------------------------"<<endl;
    }

    fout.close();
    delete[] seqLocs;
    delete[] hashLocs;
    DestroyList(items);
    DestroyList(allLines);

    cout<<"原始实验数据已导出至: "<<outCsvPath<<endl;
    return 0;
}
