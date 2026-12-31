#pragma once

#include <functional>
using namespace std;

// 直接插入排序
template <typename T, typename Compare = less<T>>
void InsertSort(T arr[], int n, Compare comp = Compare()) {
    for (int i = 1; i < n; ++i) {
        T tmp = arr[i];
        int j = i - 1;
        while (j >= 0 && comp(tmp, arr[j])) {
            arr[j + 1] = arr[j];
            --j;
        }
        arr[j + 1] = tmp;
    }
}

// 快排划分（取中点作基准，避免已排序输入退化为 O(N^2) 与爆栈）
template <typename T, typename Compare>
int Partition(T arr[], int low, int high, Compare comp) {
    int mid = low + (high - low) / 2;
    T swapTmp = arr[low];
    arr[low] = arr[mid];
    arr[mid] = swapTmp;
    T pivot = arr[low];
    while (low < high) {
        while (low < high && !comp(arr[high], pivot)) --high;
        arr[low] = arr[high];
        while (low < high && !comp(pivot, arr[low])) ++low;
        arr[high] = arr[low];
    }
    arr[low] = pivot;
    return low;
}

// 快排递归
template <typename T, typename Compare>
void QSort(T arr[], int low, int high, Compare comp) {
    if (low < high) {
        int pivotloc = Partition(arr, low, high, comp);
        QSort(arr, low, pivotloc - 1, comp);
        QSort(arr, pivotloc + 1, high, comp);
    }
}

// 快速排序
template <typename T, typename Compare = less<T>>
void QuickSort(T arr[], int n, Compare comp = Compare()) {
    if (n > 1) QSort(arr, 0, n - 1, comp);
}

// 归并合并
template <typename T, typename Compare>
void Merge(T arr[], T tmp[], int low, int mid, int high, Compare comp) {
    int i = low, j = mid + 1, k = low;
    while (i <= mid && j <= high) {
        if (!comp(arr[j], arr[i])) {
            tmp[k++] = arr[i++];
        } else {
            tmp[k++] = arr[j++];
        }
    }
    while (i <= mid) tmp[k++] = arr[i++];
    while (j <= high) tmp[k++] = arr[j++];
    for (int p = low; p <= high; ++p) arr[p] = tmp[p];
}

// 归并递归
template <typename T, typename Compare>
void MSort(T arr[], T tmp[], int low, int high, Compare comp) {
    if (low < high) {
        int mid = (low + high) / 2;
        MSort(arr, tmp, low, mid, comp);
        MSort(arr, tmp, mid + 1, high, comp);
        Merge(arr, tmp, low, mid, high, comp);
    }
}

// 归并排序
template <typename T, typename Compare = less<T>>
void MergeSort(T arr[], int n, Compare comp = Compare()) {
    if (n <= 1) return;
    T *tmp = new T[n];
    MSort(arr, tmp, 0, n - 1, comp);
    delete[] tmp;
}
