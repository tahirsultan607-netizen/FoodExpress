/*
 * ============================================================
 *  FoodExpress Dispatch Optimization Engine
 *  A DSA-driven Real-Time Food Delivery System
 *
 *  Data Structures Used:
 *   - Max-Heap (Priority Queue)    — Order Scheduling
 *   - Circular Queue               — Kitchen Load Balancing
 *   - Weighted Adjacency List      — City Map (Route Optimization)
 *   - Hash Table (Open Addressing) — Search & Retrieval
 *   - Binary Search Tree           — Sorted / Range Queries
 *   - Doubly Linked List           — Order Timeline History
 *   - Stack (Linked List)          — Undo Operations
 *
 *  Persistence:
 *   - All state auto-saved to data/ folder on every update
 *   - Full restore on startup from saved files
 *
 *  Authors: Team FoodExpress
 *  Course:  CSC-200L Data Structures and Algorithms Lab
 *  University of Engineering and Technology, Lahore
 * ============================================================
 */

#include <iostream>
#include <iomanip>
#include <string>
#include <vector>
#include <limits>

#include "Order.h"
#include "OrderScheduler.h"
#include "KitchenLoadBalancer.h"
#include "RiderDispatcher.h"
#include "RouteOptimizer.h"
#include "SearchEngine.h"
#include "OrderHistoryTracker.h"
#include "PerformanceAnalyzer.h"
#include "DataManager.h"

// ---- Global Systems ----
OrderScheduler      scheduler;
KitchenLoadBalancer kitchenLB;
RiderDispatcher     riderDispatch;
RouteOptimizer      routeOpt(5.0);   // PKR 5 per km
SearchEngine        searchEngine;
OrderHistoryTracker historyTracker;
PerformanceAnalyzer perfAnalyzer;
DataManager         dm("data");      // all files go in ./data/

int simulationTime = 0;
int nextOrderId    = 1;

// ============================================================
//  PERSISTENCE HELPERS
//  Called automatically after every state-changing operation.
// ============================================================

// Save meta, all orders, scheduler snapshot, kitchen snapshot, restaurants
void persistAll() {
    dm.saveMeta(simulationTime, nextOrderId);
    dm.saveOrders(searchEngine.getAllValues());
    dm.saveSchedulerIds(scheduler.getAllIds());
    dm.saveKitchenQueues(kitchenLB.getKitchenSnapshot());
    dm.saveRiders(riderDispatch.getRiders());
    dm.saveRestaurants(kitchenLB.getRestaurants());
    dm.saveMapNodes(routeOpt.getNodes());
    dm.saveMapEdges(routeOpt.getNodes());
}

void persistRestaurants() {
    dm.saveRestaurants(kitchenLB.getRestaurants());
}

// Lightweight save — only the pieces that changed
void persistOrders() {
    dm.saveOrders(searchEngine.getAllValues());
    dm.saveSchedulerIds(scheduler.getAllIds());
    dm.saveKitchenQueues(kitchenLB.getKitchenSnapshot());
    dm.saveRestaurants(kitchenLB.getRestaurants());
    dm.saveMeta(simulationTime, nextOrderId);
}

void persistRiders() {
    dm.saveRiders(riderDispatch.getRiders());
}

void persistMap() {
    dm.saveMapNodes(routeOpt.getNodes());
    dm.saveMapEdges(routeOpt.getNodes());
}

// ============================================================
//  STARTUP LOADER
//  Restores full system state from disk files.
// ============================================================
void loadSavedData() {
    // 1. Meta
    int savedTime = 0, savedNextId = 1;
    if (dm.loadMeta(savedTime, savedNextId)) {
        simulationTime = savedTime;
        nextOrderId    = savedNextId;
        scheduler.setCurrentTime(simulationTime);
      
    }

    // 2. Orders → into search engine (the master store)
    auto orders = dm.loadOrders();
    for (const auto& o : orders) {
        searchEngine.indexOrder(o);
        historyTracker.recordOrder(o);
    }
    

    // 3. Scheduler — rebuild heap from pending IDs
    auto pendingIds = dm.loadSchedulerIds();
    int requeued = 0;
    for (int id : pendingIds) {
        Order* o = searchEngine.findById(id);
        if (o) { scheduler.insertOrder(*o); requeued++; }
    }
    

    // 4. Kitchen queues — re-enqueue by order ID
    auto kitchenEntries = dm.loadKitchenQueues();
    int kitchenRestored = 0;
    for (auto& [restId, ordId] : kitchenEntries) {
        Order* o = searchEngine.findById(ordId);
        if (o) { kitchenLB.reEnqueue(restId, *o); kitchenRestored++; }
    }
    

    // 5. Riders
    auto riders = dm.loadRiders();
    if (!riders.empty()) {
        for (const auto& r : riders) riderDispatch.addRider(r);
        
    }

    // 6. Map nodes + edges
    auto mapNodes = dm.loadMapNodes();
    auto mapEdges = dm.loadMapEdges();
    if (!mapNodes.empty()) {
        for (auto& n : mapNodes) routeOpt.addLocation(n.id, n.name, n.x, n.y);
        for (auto& e : mapEdges) routeOpt.addRoadDirect(e.from, e.to, e.weight, e.traffic, e.blocked);
        
    }
}

// ============================================================
//  SEED DEFAULT DATA  (only if no save files exist)
// ============================================================
void seedDefaultData() {
    kitchenLB.addRestaurant(1, "Pizza Palace",  8);
    kitchenLB.addRestaurant(2, "Burger Barn",   10);
    kitchenLB.addRestaurant(3, "Spice Garden",  6);
    kitchenLB.addRestaurant(4, "Sushi Stop",    7);
    kitchenLB.addRestaurant(5, "BBQ Blast",     9);

    routeOpt.addLocation(1,  "City Center",  0,   0);
    routeOpt.addLocation(2,  "North Market", 0,   5);
    routeOpt.addLocation(3,  "East Zone",    5,   0);
    routeOpt.addLocation(4,  "West Side",   -5,   0);
    routeOpt.addLocation(5,  "South Hub",    0,  -5);
    routeOpt.addLocation(6,  "Pizza Palace", 2,   4);
    routeOpt.addLocation(7,  "Burger Barn", -3,   3);
    routeOpt.addLocation(8,  "Spice Garden", 4,  -2);
    routeOpt.addLocation(9,  "Sushi Stop",  -2,  -3);
    routeOpt.addLocation(10, "BBQ Blast",    3,   1);
    routeOpt.addLocation(11, "Airport",      7,   7);
    routeOpt.addLocation(12, "University",  -4,  -4);

    routeOpt.addRoad(1, 2, 5.0); routeOpt.addRoad(1, 3, 5.0);
    routeOpt.addRoad(1, 4, 5.0); routeOpt.addRoad(1, 5, 5.0);
    routeOpt.addRoad(1,10, 3.2); routeOpt.addRoad(2, 6, 2.2);
    routeOpt.addRoad(2, 7, 3.0); routeOpt.addRoad(2,11, 5.0);
    routeOpt.addRoad(3, 8, 3.6); routeOpt.addRoad(3,10, 2.2);
    routeOpt.addRoad(4, 7, 2.2); routeOpt.addRoad(4, 9, 3.6);
    routeOpt.addRoad(4,12, 3.6); routeOpt.addRoad(5, 8, 3.2);
    routeOpt.addRoad(5, 9, 3.2); routeOpt.addRoad(5,12, 2.2);
    routeOpt.addRoad(6,11, 5.0); routeOpt.addRoad(7,12, 4.0);
    routeOpt.addRoad(8,10, 3.6);

    riderDispatch.addRider(Rider("R001","Ali Raza",   Location(0, 0,"City Center"), 3));
    riderDispatch.addRider(Rider("R002","Ahmed Khan", Location(0, 5,"North Market"),3));
    riderDispatch.addRider(Rider("R003","Sara Malik", Location(5, 0,"East Zone"),   2));
    riderDispatch.addRider(Rider("R004","Bilal Hassan",Location(-5,0,"West Side"),  3));
    riderDispatch.addRider(Rider("R005","Zara Ali",   Location(0,-5,"South Hub"),   2));

    // Persist the seed so next launch loads from files
    persistAll();
    std::cout << "[System] Default data seeded and saved.\n";
}

// ============================================================
//  UTILITIES
// ============================================================
void clearInput() { std::cin.ignore(std::numeric_limits<std::streamsize>::max(),'\n'); }

void printHeader(const std::string& title) {
    std::cout << "\n" << std::string(62,'=') << "\n";
    std::cout << "  " << title << "\n";
    std::cout << std::string(62,'=') << "\n";
}

void printBanner() {

}

// ============================================================
//  MODULE 1: Dynamic Order Scheduling
// ============================================================
void moduleOrderScheduling() {
    printHeader("MODULE 1: DYNAMIC ORDER SCHEDULING");
    std::cout << "  Data Structure : Custom Max-Heap (Priority Queue)\n";
    std::cout << "  Complexity     : Insert O(log n), Extract O(log n), Peek O(1)\n";
    std::cout << "  Persistence    : Auto-saved after every change\n";

    int choice;
    do {
        std::cout << "\n  1. Add New Order\n";
        std::cout << "  2. View Scheduler Queue\n";
        std::cout << "  3. Process Next Order (extract)\n";
        std::cout << "  4. Cancel Order\n";
        std::cout << "  5. Update Order Priority\n";
        std::cout << "  6. Check & Mark Delayed Orders\n";
        std::cout << "  7. Reschedule Delayed Orders\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        // ---- ADD ----
        if (choice == 1) {
            Order o;
            o.id = nextOrderId++;

            std::cout << "  Customer Name : "; std::getline(std::cin, o.customerName);
            std::cout << "  Restaurant (1=Pizza Palace : 2=Burger Barn : 3=Spice Garden\n"
                         "             4=Sushi Stop  :  5=BBQ Blast): ";
            std::cin >> o.restaurantId; clearInput();
            const std::string rnames[] = {"","Pizza Palace","Burger Barn","Spice Garden","Sushi Stop","BBQ Blast"};
            o.restaurantName = (o.restaurantId >= 1 && o.restaurantId <= 5)
                               ? rnames[o.restaurantId] : "Unknown";

            std::cout << "  Category (1=VIP  2=PREMIUM  3=REGULAR): ";
            int cat; std::cin >> cat; clearInput();
            o.category = (cat==1) ? CustomerCategory::VIP
                       : (cat==2) ? CustomerCategory::PREMIUM
                                  : CustomerCategory::REGULAR;

            std::cout << "  Priority (1=highest … 10=lowest): ";
            std::cin >> o.priority; clearInput();
            std::cout << "  Prep Time (minutes): ";
            std::cin >> o.prepTime; clearInput();
            std::cout << "  Deadline  (minutes from now): ";
            std::cin >> o.deadline; clearInput();

            o.arrivalTime = simulationTime;
            o.status      = OrderStatus::PLACED;
            o.addStateTransition(OrderStatus::PLACED, simulationTime);

            scheduler.insertOrder(o);
            searchEngine.indexOrder(o);
            historyTracker.recordOrder(o);

            // --- PERSIST ---
            persistOrders();
            dm.appendHistoryEntry(o.id, statusToString(o.status),
                                  simulationTime, "Order placed");
            dm.printSaveConfirmation("New order #" + std::to_string(o.id));

            std::cout << "  [OK] Order #" << o.id << " added.\n";

        // ---- VIEW ----
        } else if (choice == 2) {
            printHeader("SCHEDULER QUEUE (" + std::to_string(scheduler.size()) + " orders)");
            scheduler.displayAll();

        // ---- PROCESS NEXT ----
        } else if (choice == 3) {
            if (scheduler.isEmpty()) {
                std::cout << "  [Scheduler is empty]\n";
            } else {
                Order o    = scheduler.extractNext();
                Order prev = o;
                o.addStateTransition(OrderStatus::ACCEPTED, simulationTime);
                searchEngine.updateOrder(o);
                historyTracker.recordStateChange(prev, o, "Extracted for processing");
                kitchenLB.assignOrder(o);
                searchEngine.updateOrder(o);

                // --- PERSIST ---
                persistOrders();
                dm.appendHistoryEntry(o.id, statusToString(o.status),
                                      simulationTime, "Processed from scheduler");
                dm.printSaveConfirmation("Order #" + std::to_string(o.id) + " processed");

                std::cout << "  [OK] Processing Order #" << o.id
                          << " for " << o.customerName << "\n";
            }

        // ---- CANCEL ----
        } else if (choice == 4) {
            std::cout << "  Order ID to cancel: ";
            int id; std::cin >> id; clearInput();

            Order* o = searchEngine.findById(id);
            if (o) {
                Order prev = *o;
                scheduler.cancelOrder(id);
                o->addStateTransition(OrderStatus::CANCELLED, simulationTime);
                historyTracker.recordStateChange(prev, *o, "Order cancelled by user");
                searchEngine.updateOrder(*o);

                // --- PERSIST ---
                persistOrders();
                dm.appendHistoryEntry(id, "CANCELLED", simulationTime, "Cancelled by user");
                dm.printSaveConfirmation("Order #" + std::to_string(id) + " cancelled");

                std::cout << "  [OK]          Order #" << id << " cancelled.\n";
            } else {
                if (scheduler.cancelOrder(id)) {
                    persistOrders();
                    dm.printSaveConfirmation("Order #" + std::to_string(id) + " removed from scheduler");
                    std::cout << "  [OK]       Order #" << id << " removed from scheduler.\n";
                } else {
                    std::cout << "  [ERR]      Order #" << id << " not found.\n";
                }
            }

        // ---- UPDATE PRIORITY ----
        } else if (choice == 5) {
            std::cout << "  Order ID: "; int id; std::cin >> id; clearInput();
            std::cout << "  New Priority (1-10): "; int pri; std::cin >> pri; clearInput();

            if (scheduler.updatePriority(id, pri)) {
                // Also update in search index
                Order* o = searchEngine.findById(id);
                if (o) { o->priority = pri; searchEngine.updateOrder(*o); }

                // --- PERSIST ---
                persistOrders();
                dm.appendHistoryEntry(id, "PRIORITY_UPDATE", simulationTime,
                                      "Priority changed to " + std::to_string(pri));
                dm.printSaveConfirmation("Priority updated for order #" + std::to_string(id));
                std::cout << "  [OK] Priority updated.\n";
            } else {
                std::cout << "  [ERR] Order not found in scheduler.\n";
            }

        // ---- CHECK DELAYED ----
        } else if (choice == 6) {
            std::cout << "  Current simulation time: " << simulationTime << "\n";
            scheduler.checkAndMarkDelayed(simulationTime);

            // Sync delayed status back to search engine
            auto pending = scheduler.getAllOrders();
            for (const auto& o : pending) {
                if (o.status == OrderStatus::DELAYED) {
                    searchEngine.updateOrder(o);
                    dm.appendHistoryEntry(o.id, "DELAYED", simulationTime, "Deadline exceeded");
                }
            }
            persistOrders();
            dm.printSaveConfirmation("Delayed check complete");

        // ---- RESCHEDULE ----
        } else if (choice == 7) {
            scheduler.rescheduleDelayed();
            persistOrders();
            dm.printSaveConfirmation("Delayed orders rescheduled");
        }

    } while (choice != 0);
}

// ============================================================
//  MODULE 2: Kitchen Load Balancing
// ============================================================
void moduleKitchenLoad() {
    printHeader("MODULE 2: KITCHEN LOAD BALANCING");
    std::cout << "  Data Structure : Circular Queue per restaurant\n";
    std::cout << "  Complexity     : Enqueue/Dequeue O(1), Rebalance O(k*n)\n";
    std::cout << "  Persistence    : Auto-saved after every change\n";

    int choice;
    do {
        std::cout << "\n  1. View Kitchen Status\n";
        std::cout << "  2. Send Order to Kitchen\n";
        std::cout << "  3. Complete Next Kitchen Order\n";
        std::cout << "  4. Trigger Rebalancing\n";
        std::cout << "  5. Estimate Wait Times\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        if (choice == 1) {
            kitchenLB.displayStatus();

        } else if (choice == 2) {
            std::cout << "  Order ID to send to kitchen: ";
            int id; std::cin >> id; clearInput();
            Order* o = searchEngine.findById(id);
            if (!o) { std::cout << "  [ERR] Order #" << id << " not found.\n"; continue; }

            Order copy = *o;
            kitchenLB.assignOrder(copy);
            copy.addStateTransition(OrderStatus::QUEUED, simulationTime);
            searchEngine.updateOrder(copy);
            historyTracker.recordStateChange(*o, copy, "Assigned to kitchen queue");

            // --- PERSIST ---
            persistOrders();
            dm.appendHistoryEntry(id, "QUEUED", simulationTime,
                                  "Queued at " + copy.restaurantName);
            dm.printSaveConfirmation("Order #" + std::to_string(id) + " in kitchen");

        } else if (choice == 3) {
            std::cout << "  Restaurant ID (1-5): ";
            int rid; std::cin >> rid; clearInput();
            if (kitchenLB.completeNext(rid)) {
                // --- PERSIST ---
                persistOrders();
                dm.appendHistoryEntry(0, "KITCHEN_COMPLETE", simulationTime,
                                      "Restaurant " + std::to_string(rid) + " completed order");
                dm.printSaveConfirmation("Kitchen order completed");
            } else {
                std::cout << "  [ERR] No orders at restaurant #" << rid << "\n";
            }

        } else if (choice == 4) {
            kitchenLB.rebalance();
            persistOrders();
            dm.logEvent(simulationTime, "REBALANCE", "Kitchen workload rebalanced");
            dm.printSaveConfirmation("Kitchen rebalanced");

        } else if (choice == 5) {
            kitchenLB.displayStatus();
            std::cout << "\n  [Est. wait = sum of prep times of all queued orders]\n";
        }

    } while (choice != 0);
}

// ============================================================
//  MODULE 3: Rider Dispatch
// ============================================================
void moduleRiderDispatch() {
    printHeader("MODULE 3: RIDER DISPATCH OPTIMIZATION");
    std::cout << "  Data Structure : Array of Riders + greedy score selection\n";
    std::cout << "  Complexity     : Assignment O(r)\n";
    std::cout << "  Persistence    : Auto-saved after every change\n";

    int choice;
    do {
        std::cout << "\n  1. View All Riders\n";
        std::cout << "  2. Assign Rider to Order\n";
        std::cout << "  3. Complete Delivery\n";
        std::cout << "  4. Update Rider Location\n";
        std::cout << "  5. Workload Balance Analysis\n";
        std::cout << "  6. Add New Rider\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        if (choice == 1) {
            riderDispatch.displayAll();

        } else if (choice == 2) {
            std::cout << "  Order ID: "; int id; std::cin >> id; clearInput();
            std::cout << "  Restaurant map-node ID: "; int locId; std::cin >> locId; clearInput();

            Order* o = searchEngine.findById(id);
            if (!o) { std::cout << "  [ERR] Order not found.\n"; continue; }

            auto* node = routeOpt.getNodeById(locId);
            Location loc(node ? node->x : 0, node ? node->y : 0,
                         node ? node->name : "Unknown");
            Order copy   = *o;
            std::string riderId = riderDispatch.assignOrder(copy, loc);

            if (!riderId.empty()) {
                copy.addStateTransition(OrderStatus::ASSIGNED, simulationTime);
                historyTracker.recordStateChange(*o, copy, "Rider assigned: " + riderId);
                searchEngine.updateOrder(copy);

                // --- PERSIST ---
                persistOrders();
                persistRiders();
                dm.appendHistoryEntry(id, "ASSIGNED", simulationTime,
                                      "Rider " + riderId + " assigned");
                dm.printSaveConfirmation("Rider " + riderId + " assigned to order #"
                                         + std::to_string(id));
            }

        } else if (choice == 3) {
            std::cout << "  Rider ID: "; std::string rid; std::cin >> rid; clearInput();
            std::cout << "  Order ID: "; int oid; std::cin >> oid; clearInput();

            if (riderDispatch.completeDelivery(rid, oid)) {
                Order* o = searchEngine.findById(oid);
                std::string restName = o ? o->restaurantName : "Unknown";
                if (o) {
                    Order prev = *o;
                    o->addStateTransition(OrderStatus::DELIVERED, simulationTime);
                    historyTracker.recordStateChange(prev, *o, "Delivered by " + rid);
                    searchEngine.updateOrder(*o);
                }
                // --- PERSIST ---
                persistOrders();
                persistRiders();
                dm.appendHistoryEntry(oid, "DELIVERED", simulationTime,
                                      "Delivered by rider " + rid);
                dm.logDelivery(oid, rid, restName, simulationTime);
                dm.logEvent(simulationTime, "DELIVERY",
                            "Order #" + std::to_string(oid) + " delivered by " + rid);
                dm.printSaveConfirmation("Order #" + std::to_string(oid) + " delivered");
            } else {
                std::cout << "  [ERR] Could not complete delivery.\n";
            }

        } else if (choice == 4) {
            std::cout << "  Rider ID: "; std::string rid; std::cin >> rid; clearInput();
            std::cout << "  New X: "; double x; std::cin >> x; clearInput();
            std::cout << "  New Y: "; double y; std::cin >> y; clearInput();

            riderDispatch.setRiderLocation(rid, Location(x, y));

            // --- PERSIST ---
            persistRiders();
            dm.printSaveConfirmation("Rider " + rid + " location updated");
            std::cout << "  [OK] Location saved.\n";

        } else if (choice == 5) {
            riderDispatch.balanceWorkload();

        } else if (choice == 6) {
            std::string id, name; double x, y; int maxLoad;
            std::cout << "  Rider ID   : "; std::cin >> id; clearInput();
            std::cout << "  Name       : "; std::getline(std::cin, name);
            std::cout << "  Location X : "; std::cin >> x; clearInput();
            std::cout << "  Location Y : "; std::cin >> y; clearInput();
            std::cout << "  Max orders : "; std::cin >> maxLoad; clearInput();

            riderDispatch.addRider(Rider(id, name, Location(x, y), maxLoad));

            // --- PERSIST ---
            persistRiders();
            dm.printSaveConfirmation("New rider " + name + " added");
            std::cout << "  [OK] Rider saved.\n";
        }

    } while (choice != 0);
}

// ============================================================
//  MODULE 4: Route Optimization
// ============================================================
void moduleRouteOptimization() {
    printHeader("MODULE 4: REAL-TIME ROUTE OPTIMIZATION");
    std::cout << "  Data Structure : Weighted Adjacency List + Custom Min-Heap\n";
    std::cout << "  Algorithm      : Dijkstra's Shortest Path\n";
    std::cout << "  Complexity     : O((V+E) log V)\n";
    std::cout << "  Persistence    : Map changes auto-saved\n";

    int choice;
    do {
        std::cout << "\n  1. View City Map\n";
        std::cout << "  2. Find Shortest Route\n";
        std::cout << "  3. Compare Two Routes\n";
        std::cout << "  4. Block / Unblock Road\n";
        std::cout << "  5. Set Traffic Condition\n";
        std::cout << "  6. Add New Location\n";
        std::cout << "  7. Add New Road\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        if (choice == 1) {
            routeOpt.displayMap();

        } else if (choice == 2) {
            std::cout << "  Source node ID: "; int src; std::cin >> src; clearInput();
            std::cout << "  Dest   node ID: "; int dst; std::cin >> dst; clearInput();
            auto result = routeOpt.shortestPath(src, dst);
            std::cout << "\n  Dijkstra Result:\n";
            routeOpt.displayPath(result);

        } else if (choice == 3) {
            std::cout << "  Route A — Source: "; int s1; std::cin >> s1; clearInput();
            std::cout << "  Route A — Dest  : "; int d1; std::cin >> d1; clearInput();
            std::cout << "  Route B — Source: "; int s2; std::cin >> s2; clearInput();
            std::cout << "  Route B — Dest  : "; int d2; std::cin >> d2; clearInput();
            routeOpt.compareRoutes(s1, d1, s2, d2);

        } else if (choice == 4) {
            std::cout << "  From node ID          : "; int f; std::cin >> f; clearInput();
            std::cout << "  To   node ID          : "; int t; std::cin >> t; clearInput();
            std::cout << "  Block(1) / Unblock(0) : "; int b; std::cin >> b; clearInput();
            routeOpt.setRoadBlocked(f, t, b == 1);

            // --- PERSIST ---
            persistMap();
            dm.printSaveConfirmation("Road " + std::to_string(f) + "->" +
                                     std::to_string(t) + (b?" BLOCKED":" UNBLOCKED"));

        } else if (choice == 5) {
            std::cout << "  From node ID: "; int f; std::cin >> f; clearInput();
            std::cout << "  To   node ID: "; int t; std::cin >> t; clearInput();
            std::cout << "  Traffic multiplier (1.0=normal, 2.0=heavy): ";
            double tr; std::cin >> tr; clearInput();
            routeOpt.setTraffic(f, t, tr);

            // --- PERSIST ---
            persistMap();
            dm.printSaveConfirmation("Traffic updated");

        } else if (choice == 6) {
            int id; std::string name; double x, y;
            std::cout << "  Node ID : "; std::cin >> id; clearInput();
            std::cout << "  Name    : "; std::getline(std::cin, name);
            std::cout << "  X       : "; std::cin >> x; clearInput();
            std::cout << "  Y       : "; std::cin >> y; clearInput();
            routeOpt.addLocation(id, name, x, y);

            // --- PERSIST ---
            persistMap();
            dm.printSaveConfirmation("Location '" + name + "' saved");
            std::cout << "  [OK] Location added.\n";

        } else if (choice == 7) {
            int f, t, bidi; double dist, traffic;
            std::cout << "  From  : "; std::cin >> f; clearInput();
            std::cout << "  To    : "; std::cin >> t; clearInput();
            std::cout << "  Dist (km): "; std::cin >> dist; clearInput();
            std::cout << "  Traffic  : "; std::cin >> traffic; clearInput();
            std::cout << "  Bidirectional (1/0): "; std::cin >> bidi; clearInput();
            routeOpt.addRoad(f, t, dist, traffic, bidi == 1);

            // --- PERSIST ---
            persistMap();
            dm.printSaveConfirmation("Road " + std::to_string(f) + "->" +
                                     std::to_string(t) + " saved");
            std::cout << "  [OK] Road added.\n";
        }

    } while (choice != 0);
}

// ============================================================
//  MODULE 5: Search & Retrieval Engine
// ============================================================
void moduleSearchRetrieval() {
    printHeader("MODULE 5: SEARCH AND RETRIEVAL ENGINE");
    std::cout << "  Data Structures : Hash Table (ID lookup) + BST (sorted/range)\n";
    std::cout << "  Complexity      : ID O(1), Range O(log n+k), Filter O(n)\n";

    int choice;
    do {
        std::cout << "\n  1. Search by Order ID\n";
        std::cout << "  2. Search by Customer Name\n";
        std::cout << "  3. Search by Restaurant\n";
        std::cout << "  4. Filter by Status\n";
        std::cout << "  5. Filter by Customer Category\n";
        std::cout << "  6. Deadline Range Query\n";
        std::cout << "  7. All Orders Sorted by Priority\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        if (choice == 1) {
            std::cout << "  Order ID: "; int id; std::cin >> id; clearInput();
            Order* o = searchEngine.findById(id);
            if (o) {
                searchEngine.printOrders({*o});
                std::cout << "  State History: ";
                for (const auto& s : o->stateHistory) std::cout << s << " -> ";
                std::cout << "\n";
            } else {
                std::cout << "  [NOT FOUND] Order #" << id << "\n";
            }
        } else if (choice == 2) {
            std::cout << "  Customer name (substring): "; std::string q; std::getline(std::cin, q);
            searchEngine.printOrders(searchEngine.searchByCustomer(q));
        } else if (choice == 3) {
            std::cout << "  Restaurant (substring): "; std::string q; std::getline(std::cin, q);
            searchEngine.printOrders(searchEngine.searchByRestaurant(q));
        } else if (choice == 4) {
            std::cout << "  Status (PLACED/ACCEPTED/QUEUED/PREPARED/ASSIGNED/"
                         "PICKED/DELIVERED/DELAYED/CANCELLED/REROUTED): ";
            std::string s; std::getline(std::cin, s);
            searchEngine.printOrders(searchEngine.searchByStatus(stringToStatus(s)));
        } else if (choice == 5) {
            std::cout << "  Category (1=VIP  2=PREMIUM  3=REGULAR): ";
            int cat; std::cin >> cat; clearInput();
            CustomerCategory c = (cat==1) ? CustomerCategory::VIP
                               : (cat==2) ? CustomerCategory::PREMIUM
                                          : CustomerCategory::REGULAR;
            searchEngine.printOrders(searchEngine.searchByCategory(c));
        } else if (choice == 6) {
            std::cout << "  Min deadline: "; int lo; std::cin >> lo; clearInput();
            std::cout << "  Max deadline: "; int hi; std::cin >> hi; clearInput();
            searchEngine.printOrders(searchEngine.getOrdersByDeadlineRange(lo, hi));
        } else if (choice == 7) {
            std::cout << "\n  All orders sorted by priority (BST inorder):\n";
            searchEngine.printOrders(searchEngine.getAllSortedByPriority());
        }
    } while (choice != 0);
}

// ============================================================
//  MODULE 6: Order History and Tracking
// ============================================================
void moduleOrderHistory() {
    printHeader("MODULE 6: ORDER HISTORY AND TRACKING");
    std::cout << "  Data Structures : Doubly Linked List (timeline) + Stack (undo)\n";
    std::cout << "  Complexity      : Record O(1), Replay O(h), Undo O(1)\n";
    std::cout << "  Persistence     : History log appended on every transition\n";

    int choice;
    do {
        std::cout << "\n  1. View Full Timeline\n";
        std::cout << "  2. View Reverse Timeline\n";
        std::cout << "  3. Track Specific Order\n";
        std::cout << "  4. View Undo History\n";
        std::cout << "  5. Undo Last Action\n";
        std::cout << "  6. View Saved History Log (from file)\n";
        std::cout << "  7. Advance Simulation Clock\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        if (choice == 1) {
            historyTracker.displayTimeline();
        } else if (choice == 2) {
            historyTracker.displayReverseTimeline();
        } else if (choice == 3) {
            std::cout << "  Order ID: "; int id; std::cin >> id; clearInput();
            historyTracker.displayOrderTimeline(id);
        } else if (choice == 4) {
            historyTracker.displayUndoStack();
        } else if (choice == 5) {
            Order restored;
            if (historyTracker.undo(restored)) {
                searchEngine.updateOrder(restored);

                // --- PERSIST ---
                persistOrders();
                dm.appendHistoryEntry(restored.id,
                                      statusToString(restored.status),
                                      simulationTime, "UNDO operation");
                dm.printSaveConfirmation("Undo saved for order #"
                                         + std::to_string(restored.id));
            }
        } else if (choice == 6) {
            // Read and display the persistent history log
            auto records = dm.loadHistory();
            if (records.empty()) {
                std::cout << "  [No history log found]\n";
            } else {
                std::cout << "\n  Persistent History Log (" << records.size() << " entries):\n";
                std::cout << std::left
                          << std::setw(8)  << "OrderID"
                          << std::setw(14) << "Status"
                          << std::setw(10) << "Time"
                          << "Description\n";
                std::cout << std::string(60,'-') << "\n";
                for (const auto& r : records) {
                    std::cout << std::left
                              << std::setw(8)  << r.orderId
                              << std::setw(14) << r.status
                              << std::setw(10) << r.timestamp
                              << r.description << "\n";
                }
            }
        } else if (choice == 7) {
            std::cout << "  Advance clock by (minutes): "; int adv; std::cin >> adv; clearInput();
            simulationTime += adv;
            scheduler.setCurrentTime(simulationTime);

            // --- PERSIST ---
            dm.saveMeta(simulationTime, nextOrderId);
            dm.logEvent(simulationTime, "CLOCK_ADVANCE",
                        "Simulation clock advanced by " + std::to_string(adv) + " min");
            dm.printSaveConfirmation("Clock advanced to t=" + std::to_string(simulationTime));
            std::cout << "  [OK] Simulation time: " << simulationTime << " min\n";
        }
    } while (choice != 0);
}

// ============================================================
//  MODULE 7: Performance Analysis
// ============================================================
void modulePerformanceAnalysis() {
    printHeader("MODULE 7: PERFORMANCE ANALYSIS");
    std::cout << "  Benchmarks for all custom data structures.\n";

    int choice;
    do {
        std::cout << "\n  1. Theoretical Complexity Table\n";
        std::cout << "  2. Benchmark Scheduler (Max-Heap)\n";
        std::cout << "  3. Benchmark Search Engine (Hash Table)\n";
        std::cout << "  4. Scalability Test (50 to 5000)\n";
        std::cout << "  5. Memory Usage Analysis\n";
        std::cout << "  6. Run Full Benchmark Suite\n";
        std::cout << "  7. View All Results\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        if      (choice == 1) { perfAnalyzer.printComplexitySummary(); }
        else if (choice == 2) {
            std::cout << "  Dataset size: "; int n; std::cin >> n; clearInput();
            perfAnalyzer.benchmarkScheduler(n);
        } else if (choice == 3) {
            std::cout << "  Dataset size: "; int n; std::cin >> n; clearInput();
            perfAnalyzer.benchmarkHashTable(n);
        } else if (choice == 4) { perfAnalyzer.runScalabilityTest(); }
        else if (choice == 5) {
            std::cout << "  n: "; int n; std::cin >> n; clearInput();
            perfAnalyzer.analyzeMemoryUsage(n);
        } else if (choice == 6) {
            std::cout << "  Dataset size: "; int n; std::cin >> n; clearInput();
            perfAnalyzer.runFullBenchmark(n);
        } else if (choice == 7) { perfAnalyzer.printResults(); }
    } while (choice != 0);
}

// ============================================================
//  MODULE 8: Scalability Simulation
// ============================================================
void moduleScalabilitySimulation() {
    printHeader("MODULE 8: SCALABILITY SIMULATION");

    std::cout << "  How many orders to simulate? ";
    int n; std::cin >> n; clearInput();

    const std::vector<std::string> cNames =
        {"Alice","Bob","Carol","Dave","Eve","Frank","Grace","Henry"};
    const std::string rnames[] =
        {"","Pizza Palace","Burger Barn","Spice Garden","Sushi Stop","BBQ Blast"};

    std::cout << "[Simulation] Generating " << n << " orders...\n";
    for (int i = 0; i < n; i++) {
        Order o;
        o.id             = nextOrderId++;
        o.customerName   = cNames[i % cNames.size()] + std::to_string(i);
        o.restaurantId   = (i % 5) + 1;
        o.restaurantName = rnames[o.restaurantId];
        o.priority       = (i % 10) + 1;
        o.prepTime       = 5 + (i % 25);
        o.deadline       = 15 + (i % 45);
        o.arrivalTime    = simulationTime + i;
        o.status         = OrderStatus::PLACED;
        const CustomerCategory cats[] =
            {CustomerCategory::VIP, CustomerCategory::PREMIUM, CustomerCategory::REGULAR};
        o.category = cats[i % 3];
        o.addStateTransition(OrderStatus::PLACED, o.arrivalTime);

        scheduler.insertOrder(o);
        searchEngine.indexOrder(o);
        historyTracker.recordOrder(o);

        if (i % 2 == 0 && !scheduler.isEmpty()) {
            Order processed = scheduler.extractNext();
            kitchenLB.assignOrder(processed);
            searchEngine.updateOrder(processed);
        }
    }

    // --- PERSIST everything after bulk generation ---
    persistAll();
    dm.logEvent(simulationTime, "SCALABILITY_SIM",
                "Auto-generated " + std::to_string(n) + " orders");
    dm.printSaveConfirmation("Scalability simulation (" + std::to_string(n) + " orders)");

    std::cout << "[Simulation] Done.\n";
    std::cout << "  Orders in scheduler : " << scheduler.size() << "\n";
    std::cout << "  Orders indexed      : " << searchEngine.totalIndexed() << "\n";
    std::cout << "  History entries     : " << historyTracker.historySize() << "\n";
    kitchenLB.displayStatus();
    riderDispatch.balanceWorkload();
}

// ============================================================
//  MODULE 9: System Reports
// ============================================================
void moduleSystemReports() {
    printHeader("MODULE 9: SYSTEM REPORTS");

    std::cout << "\n  System Summary\n";
    std::cout << "  +-----------------------------------------+\n";
    std::cout << "  |  Simulation Time : " << std::setw(6) << simulationTime << " min              |\n";
    std::cout << "  |  Orders in Queue : " << std::setw(6) << scheduler.size()             << "                  |\n";
    std::cout << "  |  Indexed Orders  : " << std::setw(6) << searchEngine.totalIndexed()  << "                  |\n";
    std::cout << "  |  History Entries : " << std::setw(6) << historyTracker.historySize() << "                  |\n";
    std::cout << "  |  Undo Depth      : " << std::setw(6) << historyTracker.undoDepth()   << "                  |\n";
    std::cout << "  |  Riders          : " << std::setw(6) << riderDispatch.riderCount()   << "                  |\n";
    std::cout << "  |  Restaurants     : " << std::setw(6) << kitchenLB.restaurantCount()  << "                  |\n";
    std::cout << "  |  Map Nodes       : " << std::setw(6) << routeOpt.nodeCount()         << "                  |\n";
    std::cout << "  +-----------------------------------------+\n";

    // Status breakdown
    std::cout << "\n  Orders by Status:\n";
    const OrderStatus statuses[] = {
        OrderStatus::PLACED, OrderStatus::ACCEPTED, OrderStatus::QUEUED,
        OrderStatus::PREPARED, OrderStatus::ASSIGNED, OrderStatus::PICKED,
        OrderStatus::DELIVERED, OrderStatus::DELAYED, OrderStatus::CANCELLED
    };
    for (auto s : statuses) {
        auto v = searchEngine.searchByStatus(s);
        if (!v.empty())
            std::cout << "    " << std::left << std::setw(12)
                      << statusToString(s) << ": " << v.size() << "\n";
    }

    kitchenLB.displayStatus();
    riderDispatch.displayAll();

    // Data files
    std::cout << "\n  Persistent Data Files (in ./data/):\n";
    const std::string files[] = {
        "orders.dat","riders.dat","scheduler.dat",
        "kitchen.dat","history.dat","map_nodes.dat","map_edges.dat","meta.dat"
    };
    for (const auto& fn : files) {
        std::ifstream f(dm.path(fn));
        std::cout << "    " << std::left << std::setw(18) << fn
                  << (f.good() ? "  [EXISTS]" : "  [NOT FOUND]") << "\n";
    }

    // Ethics
    std::cout << "\n" << std::string(62,'=') << "\n";
    std::cout << " ETHICAL & PROFESSIONAL CONSIDERATIONS\n";
    std::cout << std::string(62,'=') << "\n";
    std::cout << "  Customer Privacy  : Data written to local files only;\n";
    std::cout << "                      no network transmission.\n";
    std::cout << "  Fairness          : VIP/PREMIUM priority declared to users;\n";
    std::cout << "                      REGULAR deadlines are always respected.\n";
    std::cout << "  Rider Welfare     : maxLoad caps prevent overloading riders.\n";
    std::cout << "  Auditability      : Every state change is logged to history.dat\n";
    std::cout << "                      and is fully reversible via undo.\n";
    std::cout << "  Data Integrity    : Files flushed immediately after each write\n";
    std::cout << "                      to prevent data loss on crash.\n";
}

// ============================================================
//  MODULE 10: Data Management
// ============================================================
void moduleDataManagement() {
    printHeader("MODULE 10: DATA MANAGEMENT & PERSISTENCE");
    std::cout << "  All data auto-saved to ./data/ on every operation.\n";
    std::cout << "  Files use pipe-delimited plain text for portability.\n";

    int choice;
    do {
        std::cout << "\n  1. List Data Files (with sizes)\n";
        std::cout << "  2. Export Full Report (report.txt)\n";
        std::cout << "  3. Create Backup (data/backup/)\n";
        std::cout << "  4. View Transaction History Log\n";
        std::cout << "  5. View Delivery Log\n";
        std::cout << "  6. View Simulation Events Log\n";
        std::cout << "  7. Force Full Save Now\n";
        std::cout << "  8. View Order History by ID\n";
        std::cout << "  0. Back\n";
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        if (choice == 1) {
            dm.listDataFiles();

        } else if (choice == 2) {
            dm.exportReport(searchEngine.getAllValues(), simulationTime);

        } else if (choice == 3) {
            dm.createBackup();

        } else if (choice == 4) {
            auto records = dm.loadHistory();
            if (records.empty()) {
                std::cout << "  [No transaction history found]\n";
            } else {
                std::cout << "\n  Transaction History (" << records.size() << " entries):\n";
                std::cout << "  " << std::string(60, '-') << "\n";
                std::cout << "  " << std::left
                          << std::setw(8)  << "OrderID"
                          << std::setw(14) << "Status"
                          << std::setw(8)  << "Time"
                          << "Description\n";
                std::cout << "  " << std::string(60, '-') << "\n";
                for (const auto& r : records) {
                    std::cout << "  " << std::left
                              << std::setw(8)  << r.orderId
                              << std::setw(14) << r.status
                              << std::setw(8)  << r.timestamp
                              << r.description << "\n";
                }
            }

        } else if (choice == 5) {
            auto deliveries = dm.loadDeliveries();
            if (deliveries.empty()) {
                std::cout << "  [No deliveries recorded yet]\n";
            } else {
                std::cout << "\n  Delivery Log (" << deliveries.size() << " completed):\n";
                std::cout << "  " << std::string(60, '-') << "\n";
                std::cout << "  " << std::left
                          << std::setw(8)  << "OrderID"
                          << std::setw(10) << "Rider"
                          << std::setw(20) << "Restaurant"
                          << "Time\n";
                std::cout << "  " << std::string(60, '-') << "\n";
                for (const auto& d : deliveries) {
                    std::cout << "  " << std::left
                              << std::setw(8)  << d.orderId
                              << std::setw(10) << d.riderId
                              << std::setw(20) << d.restaurantName.substr(0,19)
                              << "t=" << d.deliveredAt << "\n";
                }
            }

        } else if (choice == 6) {
            auto events = dm.loadEvents();
            if (events.empty()) {
                std::cout << "  [No events recorded yet]\n";
            } else {
                std::cout << "\n  Simulation Events (" << events.size() << "):\n";
                std::cout << "  " << std::string(55, '-') << "\n";
                for (const auto& e : events) {
                    std::cout << "  t=" << std::left << std::setw(6) << e.timestamp
                              << "  [" << std::setw(18) << e.eventType << "]  "
                              << e.description << "\n";
                }
            }

        } else if (choice == 7) {
            persistAll();
            dm.logEvent(simulationTime, "MANUAL_SAVE", "User triggered full save");
            dm.printSaveConfirmation("Full system state (manual)");

        } else if (choice == 8) {
            std::cout << "  Order ID: "; int id; std::cin >> id; clearInput();
            auto records = dm.loadHistory();
            bool found = false;
            std::cout << "\n  History for Order #" << id << ":\n";
            std::cout << "  " << std::string(50, '-') << "\n";
            for (const auto& r : records) {
                if (r.orderId == id) {
                    std::cout << "  t=" << std::left << std::setw(6) << r.timestamp
                              << "  " << std::setw(14) << r.status
                              << "  " << r.description << "\n";
                    found = true;
                }
            }
            if (!found) std::cout << "  [No history entries for order #" << id << "]\n";
        }
    } while (choice != 0);
}

// ============================================================
//  MAIN
// ============================================================
int main() {
    printBanner();
    

    if (dm.hasSavedData()) {
        
        // Load restaurant config from file (preserves totalProcessed)
        auto restRecords = dm.loadRestaurants();
        if (!restRecords.empty()) {
            for (const auto& r : restRecords)
                kitchenLB.addRestaurant(r.id, r.name, r.capacity);
        } else {
            kitchenLB.addRestaurant(1,"Pizza Palace", 8);
            kitchenLB.addRestaurant(2,"Burger Barn",  10);
            kitchenLB.addRestaurant(3,"Spice Garden", 6);
            kitchenLB.addRestaurant(4,"Sushi Stop",   7);
            kitchenLB.addRestaurant(5,"BBQ Blast",    9);
        }
        loadSavedData();
        
    } else {
        
        seedDefaultData();
    }

    int choice;
    do {
        std::cout << "\n";
        std::cout << " +================================================+\n";
        std::cout << " |   FoodExpress Dispatch Optimization Engine     |\n";
        std::cout << " +================================================+\n";
        std::cout << "    1.  Dynamic Order Scheduling                  \n";
        std::cout << "    2.  Kitchen Load Analysis                     \n";
        std::cout << "    3.  Rider Dispatch Optimization               \n";
        std::cout << "    4.  Route Optimization                        \n";
        std::cout << "    5.  Search and Retrieval Engine               \n";
        std::cout << "    6.  Order History Tracking                    \n";
        std::cout << "    7.  Performance Analysis                      \n";
        std::cout << "    8.  Scalability Simulation                    \n";
        std::cout << "    9.  System Reports                            \n";
        std::cout << "    10. Data Management & Persistence             \n";
        std::cout << "    0.  Exit                                      \n";
       
        std::cout << "  Choice: ";
        std::cin >> choice;
        clearInput();

        switch (choice) {
            case 1: moduleOrderScheduling();     break;
            case 2: moduleKitchenLoad();         break;
            case 3: moduleRiderDispatch();        break;
            case 4: moduleRouteOptimization();    break;
            case 5: moduleSearchRetrieval();      break;
            case 6: moduleOrderHistory();         break;
            case 7: modulePerformanceAnalysis();  break;
            case 8: moduleScalabilitySimulation();break;
            case 9: moduleSystemReports();        break;
            case 10: moduleDataManagement();       break;
            case 0:
                // Final full save before exit
                persistAll();
                dm.printSaveConfirmation("Full system state on exit");
                std::cout << "\n  Goodbye! All data saved to ./data/\n\n";
                break;
            default:
                std::cout << "  Invalid choice.\n";
        }
    } while (choice != 0);

    return 0;
}
