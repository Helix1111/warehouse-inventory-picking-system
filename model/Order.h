#pragma once
#include<string>
using namespace std;

struct Order {
    string order_id;  //领料单号，按编号依次接收
    string line_name;  //领用生产线
};