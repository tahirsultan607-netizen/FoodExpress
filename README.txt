# FoodExpress Dispatch Optimization Engine  v2.0
# CSC-200L Data Structures and Algorithms Lab — UET Lahore
# With Full File Persistence

===========================================================
HOW TO OPEN IN VISUAL STUDIO
===========================================================
1. Extract this ZIP anywhere (e.g. C:\Projects\FoodExpress)
2. Double-click FoodExpress.sln
3. Press Ctrl+F5 (Start Without Debugging) to build and run
4. A console window opens with the FoodExpress menu

Requires: Visual Studio 2019 or 2022
          Desktop development with C++ workload installed

===========================================================
PROJECT STRUCTURE
===========================================================
FoodExpress.sln                  <- Double-click to open
FoodExpress/
  main.cpp                       <- Entry point + all 10 modules
  Order.h / Order.cpp            <- Order struct, enums
  OrderScheduler.h               <- Module 1:  Max-Heap
  KitchenLoadBalancer.h          <- Module 2:  Circular Queue
  RiderDispatcher.h              <- Module 3:  Rider assignment
  RouteOptimizer.h               <- Module 4:  Dijkstra + Min-Heap
  SearchEngine.h                 <- Module 5:  Hash Table + BST
  OrderHistoryTracker.h          <- Module 6:  Linked List + Stack
  PerformanceAnalyzer.h          <- Module 7:  Benchmarks
  DataManager.h                  <- Persistence layer (NEW)

===========================================================
DATA PERSISTENCE
===========================================================
All data is automatically saved to a  data/  folder created
next to the executable. Every single change writes to disk
immediately — no manual save needed.

  data/orders.dat       All orders + full state history
  data/scheduler.dat    Pending order IDs (heap snapshot)
  data/kitchen.dat      Per-restaurant queue contents
  data/riders.dat       Rider locations, loads, assignments
  data/restaurants.dat  Restaurant capacities + processed count
  data/map_nodes.dat    City graph nodes
  data/map_edges.dat    Roads with traffic & blocked state
  data/meta.dat         Simulation clock + next order ID
  data/history.dat      Append-only audit log (never erased)
  data/deliveries.dat   Completed delivery log
  data/events.dat       System events (clock, rebalance, etc.)
  data/report.txt       Human-readable export (Module 10)
  data/backup/          Backup copies (Module 10 -> option 3)

On next launch the program detects the data/ folder and
fully restores all state — orders, scheduler heap, kitchen
queues, riders, and city map — before the menu appears.

===========================================================
DATA STRUCTURES  (all custom, no STL containers for core)
===========================================================
Module  Data Structure          Time Complexity
------  ----------------------  ----------------------
1       Max-Heap                Insert/Extract O(log n)
2       Circular Queue          Enqueue/Dequeue O(1)
3       Array + greedy scoring  Rider assign O(r)
4       Adjacency List+MinHeap  Dijkstra O((V+E)logV)
5       Hash Table (open addr.) ID lookup O(1) avg
5       Binary Search Tree      Range query O(log n+k)
6       Doubly Linked List      Record O(1), Replay O(n)
6       Linked Stack            Undo O(1)
