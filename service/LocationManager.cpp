//任务二

#include"service/LocationManager.h"
#include"ds/Search.h"
#include"ds/Sort.h"
#include"ds/StringMatch.h"
#include<fstream>
#include<sstream>
using namespace std;

static int FindPartIndexByLocation(const PartManager &pm, const string &location_id) {
    return Search_Seq(pm.parts, location_id, [](const Part &p) -> const string & {
        return p.location_id;
    });
}  //根据货位编号查找配件索引

static LocationView BuildLocationView(const LocationManager &lm, const PartManager &pm, const string &location_id) {
    LocationView view;
    view.location_id = location_id;
    view.zone="";
    view.rack_id="";
    view.part_empty=true;

    int Index=FindLocationIndexById(lm, location_id);
    if(Index!=-1){
        view.zone=lm.nodes.elem[Index].zone;
        view.rack_id=lm.nodes.elem[Index].rack_id;
    }

    int partIndex=FindPartIndexByLocation(pm, location_id);
    if(partIndex!=-1){
        view.part_empty=false;
        view.part=pm.parts.elem[partIndex];
    }
    return view;
}  //根据货位编号构建LocationView对象

static void SortViewsByLocation(SqList<LocationView> &list) {
    QuickSort(list.elem, list.length, [](const LocationView &a, const LocationView &b) {
        return a.location_id < b.location_id;
    });
}  //对LocationView列表按货位编号排序

void InitLocationManager(LocationManager &lm) {
    InitTree(lm.tree);
    InitList(lm.nodes);
}

void DestroyLocationManager(LocationManager &lm) {
    DestroyTree(lm.tree);
    DestroyList(lm.nodes);
}

void ClearLocationManager(LocationManager &lm) {
    DestroyTree(lm.tree);
    InitTree(lm.tree);
    ClearList(lm.nodes);
}

static string CleanCsvField(string s) {
    if (s.size() >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB && (unsigned char)s[2] == 0xBF) {
        s.erase(0, 3);
    }
    size_t l = 0, r = s.size();
    while (l < r && (s[l] == ' ' || s[l] == '\t' || s[l] == '\r' || s[l] == '\n')) l++;
    while (r > l && (s[r - 1] == ' ' || s[r - 1] == '\t' || s[r - 1] == '\r' || s[r - 1] == '\n')) r--;
    return s.substr(l, r - l);
}

bool LoadLocationsFromCSV(LocationManager &lm,const string &filepath) {
    ifstream file(filepath);
    if (!file.is_open()) {
        return false;
    }

    ClearLocationManager(lm);
    string line;
    if(!getline(file, line)) {
        return false;
    }

    while(getline(file, line)) {
        if(!line.empty()&&line.back()=='\r') line.pop_back();
        if(line.empty()) continue;

        stringstream ss(line);
        LocationNode node;
        if(!getline(ss, node.node_id, ',')) continue;
        if(!getline(ss, node.kind, ',')) continue;
        if(!getline(ss, node.zone, ',')) node.zone = "";
        if(!getline(ss, node.rack_id, ',')) node.rack_id = "";

        node.node_id = CleanCsvField(node.node_id);
        node.kind = CleanCsvField(node.kind);
        node.zone = CleanCsvField(node.zone);
        node.rack_id = CleanCsvField(node.rack_id);
        if(node.node_id.empty() || node.kind.empty()) continue;

        ListPushBack(lm.nodes, node);
        if(node.kind=="货位"){
            AddLocation(lm.tree, node.zone, node.rack_id, node.node_id);
        }
    }
    return true;
}

int FindLocationIndexById(const LocationManager &lm,const string &node_id) {
    return Search_Seq(lm.nodes, node_id, [](const LocationNode &n) -> const string & {
        return n.node_id;
    });
}

bool QueryByZone(const LocationManager &lm, const PartManager &pm,const string &zone, SqList<LocationView> &outList) {
    ClearList(outList);
    SqList<string>locationIds;
    InitList(locationIds);
    if(!GetLocationsByZone(lm.tree, zone, locationIds)){
        DestroyList(locationIds);
        return false;
    }
    for(int i=0;i<locationIds.length;i++){
        ListPushBack(outList, BuildLocationView(lm, pm, locationIds.elem[i]));
    }
    DestroyList(locationIds);
    SortViewsByLocation(outList);
    return outList.length>0;
}

bool QueryByRack(const LocationManager &lm, const PartManager &pm,const string &rack_id, SqList<LocationView> &outList) {
    ClearList(outList);
    SqList<string>locationIds;
    InitList(locationIds);
    if(!GetLocationsByRack(lm.tree, rack_id, locationIds)){
        DestroyList(locationIds);
        return false;
    }
    for(int i=0;i<locationIds.length;i++){
        ListPushBack(outList, BuildLocationView(lm, pm, locationIds.elem[i]));
    }
    DestroyList(locationIds);
    SortViewsByLocation(outList);
    return outList.length>0;
}

void SearchByKeyword(const LocationManager &lm, const PartManager &pm,
                     const string &keyword, SqList<LocationView> &outList,
                     const string &zoneFilter) {
    ClearList(outList);
    if (keyword.empty()) return;

    if (!zoneFilter.empty()) {
        SqList<string> locIds;
        InitList(locIds);
        if (GetLocationsByZone(lm.tree, zoneFilter, locIds)) {
            for (int i = 0; i < locIds.length; ++i) {
                LocationView view = BuildLocationView(lm, pm, locIds.elem[i]);
                if (!view.part_empty &&
                    (Index_KMP(view.part.name, keyword) != -1 ||
                     Index_KMP(view.part.spec, keyword) != -1)) {
                    ListPushBack(outList, view);
                }
            }
        }
        DestroyList(locIds);
    } else {
        for (int i = 0; i < pm.parts.length; ++i) {
            const Part &p = pm.parts.elem[i];
            if (Index_KMP(p.name, keyword) != -1 || Index_KMP(p.spec, keyword) != -1) {
                ListPushBack(outList, BuildLocationView(lm, pm, p.location_id));
            }
        }
    }

    SortViewsByLocation(outList);
}