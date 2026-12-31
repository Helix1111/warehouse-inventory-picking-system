//任务五：拣货路线规划结果与策略对比模型
#pragma once
#include<string>
#include"ds/SeqList.h"
using namespace std;

//单个拣货批次的路线规划结果
struct RouteResult{
    int batch_id; //批次编号
    string strategy_name; //策略名称
    SqList<string> visit_locations; //实际依次拣货的货位顺序
    SqList<string> full_path; //从出库口出发并返回的完整节点路径序列
    int total_distance; //本批往返总距离（米）
    int repeat_count; //本批重复经过同一双向通道的次数
    bool reachable; //所有路段是否均可到达
};

//多批次策略对比汇总结果
struct StrategySummary{
    string strategy_name; //策略名称
    int batch_count; //总批次数
    int total_distance; //所有批次往返总距离之和（米）
    int total_repeats; //所有批次通道重复通行次数之和
};
