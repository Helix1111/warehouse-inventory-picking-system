//配件与初始库存

#pragma once
#include<string>
using namespace std;

struct Part{
    string part_id;  //配件编码
    string name;  //配件名
    string spec;  //规格
    string location_id;  //固定货位编号
    string stock;  //期初库存（件）
};   //items.csv