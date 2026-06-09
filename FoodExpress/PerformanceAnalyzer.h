#pragma once
#include "Order.h"
#include "OrderScheduler.h"
#include "SearchEngine.h"
#include <vector>
#include <string>
#include <iostream>
#include <iomanip>
#include <chrono>
#include <cmath>
#include <numeric>
#include <random>

using namespace std::chrono;

struct BenchmarkResult {
    std::string operation;
    int datasetSize;
    double avgTimeUs;   // microseconds
    double minTimeUs;
    double maxTimeUs;
    std::string complexity;
};

class PerformanceAnalyzer {
private:
    std::vector<BenchmarkResult> results;

    std::string generateName(int i) {
        std::vector<std::string> names = {"Ali","Sara","Ahmed","Fatima","Omar","Zara","Hassan","Maria"};
        return names[i % names.size()] + std::to_string(i);
    }

    std::string generateRestaurant(int i) {
        std::vector<std::string> rests = {"Pizza Palace","Burger Barn","Spice Garden","Sushi Stop","BBQ Blast"};
        return rests[i % rests.size()];
    }

    Order generateOrder(int id) {
        Order o;
        o.id = id;
        o.customerName = generateName(id);
        o.restaurantName = generateRestaurant(id);
        o.restaurantId = (id % 5) + 1;
        o.priority = (id % 10) + 1;
        o.prepTime = 5 + (id % 25);
        o.deadline = 15 + (id % 45);
        o.arrivalTime = id;
        o.status = OrderStatus::PLACED;
        CustomerCategory cats[] = {CustomerCategory::VIP, CustomerCategory::PREMIUM, CustomerCategory::REGULAR};
        o.category = cats[id % 3];
        return o;
    }

    // Run operation N times and collect timings
    template<typename Func>
    std::vector<double> measureTimes(Func func, int iterations) {
        std::vector<double> times;
        for (int i = 0; i < iterations; i++) {
            auto start = high_resolution_clock::now();
            func(i);
            auto end = high_resolution_clock::now();
            double us = duration_cast<nanoseconds>(end - start).count() / 1000.0;
            times.push_back(us);
        }
        return times;
    }

    double mean(const std::vector<double>& v) {
        return std::accumulate(v.begin(), v.end(), 0.0) / v.size();
    }
    double minVal(const std::vector<double>& v) { return *std::min_element(v.begin(), v.end()); }
    double maxVal(const std::vector<double>& v) { return *std::max_element(v.begin(), v.end()); }

public:

    // -------------------------------------------------------
    // 1. Priority Queue (Heap) Insertion & Extraction Benchmark
    // -------------------------------------------------------
    void benchmarkScheduler(int maxN = 1000) {
        std::cout << "\n[Perf] Benchmarking Order Scheduler (Max-Heap)...\n";
        std::vector<int> sizes = {100, 250, 500, 1000};
        if (maxN > 1000) sizes.push_back(maxN);

        for (int n : sizes) {
            OrderScheduler sched;
            // Pre-fill
            std::vector<double> insertTimes, extractTimes;
            for (int i = 0; i < n; i++) {
                Order o = generateOrder(i);
                auto s = high_resolution_clock::now();
                sched.insertOrder(o);
                auto e = high_resolution_clock::now();
                insertTimes.push_back(duration_cast<nanoseconds>(e-s).count()/1000.0);
            }
            OrderScheduler sched2;
            for (int i = 0; i < n; i++) sched2.insertOrder(generateOrder(i));
            for (int i = 0; i < n; i++) {
                auto s = high_resolution_clock::now();
                sched2.extractNext();
                auto e = high_resolution_clock::now();
                extractTimes.push_back(duration_cast<nanoseconds>(e-s).count()/1000.0);
            }

            results.push_back({"Heap Insert", n, mean(insertTimes), minVal(insertTimes), maxVal(insertTimes), "O(log n)"});
            results.push_back({"Heap Extract", n, mean(extractTimes), minVal(extractTimes), maxVal(extractTimes), "O(log n)"});

            std::cout << "  n=" << std::setw(5) << n
                      << " | Insert avg: " << std::fixed << std::setprecision(3) << mean(insertTimes) << " μs"
                      << " | Extract avg: " << mean(extractTimes) << " μs\n";
        }
    }

    // -------------------------------------------------------
    // 2. Hash Table Benchmark
    // -------------------------------------------------------
    void benchmarkHashTable(int maxN = 1000) {
        std::cout << "\n[Perf] Benchmarking Hash Table (Search Engine)...\n";
        std::vector<int> sizes = {100, 500, 1000};
        if (maxN > 1000) sizes.push_back(maxN);

        for (int n : sizes) {
            SearchEngine engine;
            for (int i = 1; i <= n; i++) engine.indexOrder(generateOrder(i));

            std::vector<double> searchTimes, insertTimes;
            for (int i = 1; i <= n; i++) {
                auto s = high_resolution_clock::now();
                engine.findById(i);
                auto e = high_resolution_clock::now();
                searchTimes.push_back(duration_cast<nanoseconds>(e-s).count()/1000.0);
            }
            for (int i = n+1; i <= n+100; i++) {
                Order o = generateOrder(i);
                auto s = high_resolution_clock::now();
                engine.indexOrder(o);
                auto e = high_resolution_clock::now();
                insertTimes.push_back(duration_cast<nanoseconds>(e-s).count()/1000.0);
            }

            results.push_back({"Hash Search", n, mean(searchTimes), minVal(searchTimes), maxVal(searchTimes), "O(1) avg"});
            results.push_back({"Hash Insert", n, mean(insertTimes), minVal(insertTimes), maxVal(insertTimes), "O(1) avg"});

            std::cout << "  n=" << std::setw(5) << n
                      << " | Search avg: " << std::fixed << std::setprecision(3) << mean(searchTimes) << " μs"
                      << " | Insert avg: " << mean(insertTimes) << " μs\n";
        }
    }

    // -------------------------------------------------------
    // 3. Scalability Simulation
    // -------------------------------------------------------
    void runScalabilityTest() {
        std::cout << "\n[Perf] Scalability Simulation (50 → 5000 orders)...\n";
        std::vector<int> sizes = {50, 100, 500, 1000, 2000, 5000};

        std::cout << std::left
                  << std::setw(8) << "Size"
                  << std::setw(18) << "Heap Insert(μs)"
                  << std::setw(18) << "Hash Search(μs)"
                  << std::setw(16) << "Heap log(n)"
                  << "\n";
        std::cout << std::string(60, '-') << "\n";

        for (int n : sizes) {
            // Heap
            OrderScheduler sched;
            double heapTotal = 0;
            for (int i = 0; i < n; i++) {
                Order o = generateOrder(i);
                auto s = high_resolution_clock::now();
                sched.insertOrder(o);
                auto e = high_resolution_clock::now();
                heapTotal += duration_cast<nanoseconds>(e-s).count()/1000.0;
            }

            // Hash
            SearchEngine engine;
            for (int i = 1; i <= n; i++) engine.indexOrder(generateOrder(i));
            double hashTotal = 0;
            for (int i = 1; i <= n; i++) {
                auto s = high_resolution_clock::now();
                engine.findById(i);
                auto e = high_resolution_clock::now();
                hashTotal += duration_cast<nanoseconds>(e-s).count()/1000.0;
            }

            double heapAvg = heapTotal / n;
            double hashAvg = hashTotal / n;
            double logN = std::log2(n);

            std::cout << std::left
                      << std::setw(8) << n
                      << std::setw(18) << std::fixed << std::setprecision(4) << heapAvg
                      << std::setw(18) << std::fixed << std::setprecision(4) << hashAvg
                      << std::setw(16) << std::fixed << std::setprecision(2) << logN
                      << "\n";
        }
    }

    // -------------------------------------------------------
    // 4. Memory Usage Estimation
    // -------------------------------------------------------
    void analyzeMemoryUsage(int n) {
        std::cout << "\n[Perf] Memory Usage Analysis for n=" << n << " orders:\n";

        size_t orderSize = sizeof(Order);
        size_t heapNodeSize = orderSize + sizeof(int); // HeapNode
        size_t hashSlotSize = orderSize + sizeof(int) + 2*sizeof(bool);
        size_t listNodeSize = orderSize + 2*sizeof(void*);

        std::cout << "  sizeof(Order)         = " << orderSize << " bytes\n";
        std::cout << "  Heap (n nodes)        ≈ " << (heapNodeSize * n) / 1024 << " KB\n";
        std::cout << "  Hash Table (1.4x load)≈ " << (hashSlotSize * n * 14/10) / 1024 << " KB\n";
        std::cout << "  Linked List (n nodes) ≈ " << (listNodeSize * n) / 1024 << " KB\n";
        std::cout << "  BST (n nodes)         ≈ " << ((sizeof(int)*2 + 2*sizeof(void*)) * n) / 1024 << " KB\n";
        size_t total = (heapNodeSize + hashSlotSize*14/10 + listNodeSize + sizeof(int)*2 + 2*sizeof(void*)) * n;
        std::cout << "  Total estimated       ≈ " << total / 1024 << " KB\n";
    }

    // -------------------------------------------------------
    // 5. Print Complexity Summary Table
    // -------------------------------------------------------
    void printComplexitySummary() {
        std::cout << "\n" << std::string(90, '=') << "\n";
        std::cout << " THEORETICAL COMPLEXITY ANALYSIS\n";
        std::cout << std::string(90, '=') << "\n";
        std::cout << std::left
                  << std::setw(35) << "Module / Operation"
                  << std::setw(18) << "Data Structure"
                  << std::setw(14) << "Time"
                  << std::setw(12) << "Space"
                  << "Justification\n";
        std::cout << std::string(90, '-') << "\n";

        auto row = [](const std::string& op, const std::string& ds,
                      const std::string& time, const std::string& space,
                      const std::string& just) {
            std::cout << std::left
                      << std::setw(35) << op
                      << std::setw(18) << ds
                      << std::setw(14) << time
                      << std::setw(12) << space
                      << just << "\n";
        };

        row("Order Insert (Scheduler)",   "Max-Heap",       "O(log n)",  "O(n)",  "Heapify-up from leaf");
        row("Order Extract (Scheduler)",  "Max-Heap",       "O(log n)",  "O(n)",  "Heapify-down from root");
        row("Priority Update",            "Max-Heap",       "O(n+log n)","O(n)",  "Find O(n) + fix O(log n)");
        row("Order Cancel",               "Max-Heap",       "O(n)",      "O(n)",  "Linear search required");
        row("ID Lookup (Search Engine)",  "Hash Table",     "O(1) avg",  "O(n)",  "Hash + linear probe");
        row("Name/Status Filter",         "Hash Table",     "O(n)",      "O(n)",  "Full scan required");
        row("Deadline Range Query",        "BST",            "O(log n+k)","O(n)",  "BST range traversal");
        row("Insert to BST",              "BST",            "O(log n)",  "O(n)",  "Balanced on avg input");
        row("Kitchen Queue Enqueue",      "Circular Queue", "O(1)",      "O(k)",  "Array-based, modular idx");
        row("Kitchen Queue Dequeue",      "Circular Queue", "O(1)",      "O(k)",  "Array-based, modular idx");
        row("Rider Selection",            "Array Scan",     "O(r)",      "O(r)",  "r = number of riders");
        row("Shortest Path (Dijkstra)",   "Adj. List+Heap", "O((V+E)logV)","O(V)","Min-heap relaxation");
        row("History Record",             "Doubly Linked List","O(1)",   "O(h)",  "Append to tail");
        row("Undo Pop",                   "Stack (LL)",     "O(1)",      "O(u)",  "LIFO stack pop");
        row("Kitchen Rebalance",          "Array",          "O(k*n)",    "O(1)",  "k restaurants, n orders");

        std::cout << "\n  n=orders, k=kitchens, r=riders, V=vertices, E=edges, h=history, u=undo depth\n";
    }

    // -------------------------------------------------------
    // 6. Print All Benchmark Results
    // -------------------------------------------------------
    void printResults() {
        if (results.empty()) { std::cout << "  [No benchmarks run yet]\n"; return; }
        std::cout << "\n" << std::string(80, '=') << "\n";
        std::cout << " EXPERIMENTAL BENCHMARK RESULTS\n";
        std::cout << std::string(80, '=') << "\n";
        std::cout << std::left
                  << std::setw(18) << "Operation"
                  << std::setw(8)  << "n"
                  << std::setw(14) << "Avg (μs)"
                  << std::setw(14) << "Min (μs)"
                  << std::setw(14) << "Max (μs)"
                  << "Complexity\n";
        std::cout << std::string(80, '-') << "\n";
        for (const auto& r : results) {
            std::cout << std::left
                      << std::setw(18) << r.operation
                      << std::setw(8)  << r.datasetSize
                      << std::setw(14) << std::fixed << std::setprecision(4) << r.avgTimeUs
                      << std::setw(14) << r.minTimeUs
                      << std::setw(14) << r.maxTimeUs
                      << r.complexity << "\n";
        }
    }

    void runFullBenchmark(int datasetSize = 1000) {
        benchmarkScheduler(datasetSize);
        benchmarkHashTable(datasetSize);
        runScalabilityTest();
        analyzeMemoryUsage(datasetSize);
        printComplexitySummary();
        printResults();
    }
};
