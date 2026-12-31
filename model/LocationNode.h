//任务二

#pragma once
#include<string>
#include "model/Part.h"
using namespace std;

struct LocationNode{
    string node_id;  //节点编号
    string kind; //出库口、路口或货位
    string zone;  //所属库区
    string rack_id;  //货架编号
};

struct LocationView{
    string zone;         //所属库区
    string rack_id;      //所属货架
    string location_id;  //货位编号
    bool part_empty;     //该货位是否为空
    Part part;           //存放的配件信息
};