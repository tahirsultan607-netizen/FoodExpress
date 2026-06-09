#pragma once
// ============================================================
//  DataManager.h — File Persistence Layer
//  Handles save/load for all FoodExpress data using plain text
//  CSV-style files. Every write is an immediate flush to disk.
//
//  Files created in the data/ folder next to the executable:
//    data/orders.dat        — all orders (master record)
//    data/riders.dat        — rider fleet state
//    data/scheduler.dat     — orders still pending in heap
//    data/kitchen.dat       — per-restaurant queue snapshots
//    data/history.dat       — full order timeline log
//    data/map_nodes.dat     — city graph nodes
//    data/map_edges.dat     — city graph edges
//    data/meta.dat          — simulationTime, nextOrderId
// ============================================================

#include "Order.h"
#include "RiderDispatcher.h"
#include "RouteOptimizer.h"

#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <iostream>
#include <iomanip>
#include <sys/stat.h>   // mkdir / _mkdir

#ifdef _WIN32
#include <direct.h>
#define MKDIR(p) _mkdir(p)
#else
#include <unistd.h>
#define MKDIR(p) mkdir(p, 0755)
#endif

// ---- helpers -----------------------------------------------
namespace dm_detail {

// Replace every | in a string with [PIPE] so fields never break
inline std::string escape(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) {
        if (c == '|') r += "[PIPE]";
        else if (c == '\n') r += "[NL]";
        else r += c;
    }
    return r;
}

inline std::string unescape(const std::string& s) {
    std::string r = s;
    size_t p = 0;
    while ((p = r.find("[PIPE]", p)) != std::string::npos) { r.replace(p, 6, "|"); p++; }
    p = 0;
    while ((p = r.find("[NL]", p)) != std::string::npos) { r.replace(p, 4, "\n"); p++; }
    return r;
}

// Split a line by delimiter
inline std::vector<std::string> split(const std::string& line, char delim = '|') {
    std::vector<std::string> tokens;
    std::istringstream ss(line);
    std::string tok;
    while (std::getline(ss, tok, delim)) tokens.push_back(tok);
    return tokens;
}

inline int toInt(const std::string& s) {
    try { return std::stoi(s); } catch (...) { return 0; }
}
inline double toDouble(const std::string& s) {
    try { return std::stod(s); } catch (...) { return 0.0; }
}

} // namespace dm_detail

// ============================================================
class DataManager {
public:
    std::string dataDir;

    DataManager(const std::string& dir = "data") : dataDir(dir) {
        MKDIR(dataDir.c_str());
    }

    std::string path(const std::string& filename) const {
        return dataDir + "/" + filename;
    }

    // --------------------------------------------------------
    //  META  (simulationTime, nextOrderId)
    // --------------------------------------------------------
    void saveMeta(int simulationTime, int nextOrderId) const {
        std::ofstream f(path("meta.dat"), std::ios::trunc);
        if (!f) { std::cerr << "[DataManager] Cannot write meta.dat\n"; return; }
        f << simulationTime << "\n" << nextOrderId << "\n";
        f.flush();
    }

    bool loadMeta(int& simulationTime, int& nextOrderId) const {
        std::ifstream f(path("meta.dat"));
        if (!f) return false;
        f >> simulationTime >> nextOrderId;
        return true;
    }

    // --------------------------------------------------------
    //  ORDERS
    //  Format per line:
    //  id|customerName|restaurantName|restaurantId|category|
    //  priority|prepTime|deadline|arrivalTime|status|riderId|
    //  route|stateHistory(;-separated)|timestamps(;-separated)
    // --------------------------------------------------------
    void saveOrders(const std::vector<Order>& orders) const {
        std::ofstream f(path("orders.dat"), std::ios::trunc);
        if (!f) { std::cerr << "[DataManager] Cannot write orders.dat\n"; return; }

        for (const auto& o : orders) {
            // Build state history string
            std::string hist;
            for (size_t i = 0; i < o.stateHistory.size(); i++) {
                if (i) hist += ";";
                hist += dm_detail::escape(o.stateHistory[i]);
            }
            std::string ts;
            for (size_t i = 0; i < o.timestamps.size(); i++) {
                if (i) ts += ";";
                ts += std::to_string(o.timestamps[i]);
            }

            f << o.id                                   << "|"
              << dm_detail::escape(o.customerName)       << "|"
              << dm_detail::escape(o.restaurantName)     << "|"
              << o.restaurantId                          << "|"
              << static_cast<int>(o.category)            << "|"
              << o.priority                              << "|"
              << o.prepTime                              << "|"
              << o.deadline                              << "|"
              << o.arrivalTime                           << "|"
              << static_cast<int>(o.status)              << "|"
              << dm_detail::escape(o.riderId)             << "|"
              << dm_detail::escape(o.route)               << "|"
              << hist                                    << "|"
              << ts                                      << "\n";
        }
        f.flush();
    }

    Order parseOrder(const std::string& line) const {
        using namespace dm_detail;
        auto t = split(line);
        if (t.size() < 14) return Order();

        Order o;
        o.id             = toInt(t[0]);
        o.customerName   = unescape(t[1]);
        o.restaurantName = unescape(t[2]);
        o.restaurantId   = toInt(t[3]);
        o.category       = static_cast<CustomerCategory>(toInt(t[4]));
        o.priority       = toInt(t[5]);
        o.prepTime       = toInt(t[6]);
        o.deadline       = toInt(t[7]);
        o.arrivalTime    = toInt(t[8]);
        o.status         = static_cast<OrderStatus>(toInt(t[9]));
        o.riderId        = unescape(t[10]);
        o.route          = unescape(t[11]);

        // State history
        if (!t[12].empty()) {
            std::istringstream sh(t[12]);
            std::string s;
            while (std::getline(sh, s, ';'))
                if (!s.empty()) o.stateHistory.push_back(unescape(s));
        }
        // Timestamps
        if (t.size() > 13 && !t[13].empty()) {
            std::istringstream ts(t[13]);
            std::string s;
            while (std::getline(ts, s, ';'))
                if (!s.empty()) o.timestamps.push_back(toInt(s));
        }
        return o;
    }

    std::vector<Order> loadOrders() const {
        std::vector<Order> orders;
        std::ifstream f(path("orders.dat"));
        if (!f) return orders;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            orders.push_back(parseOrder(line));
        }
        return orders;
    }

    // Append a single order (faster than full rewrite for new orders)
    void appendOrder(const Order& o) const {
        std::ofstream f(path("orders.dat"), std::ios::app);
        if (!f) { std::cerr << "[DataManager] Cannot append to orders.dat\n"; return; }

        std::string hist;
        for (size_t i = 0; i < o.stateHistory.size(); i++) {
            if (i) hist += ";";
            hist += dm_detail::escape(o.stateHistory[i]);
        }
        std::string ts;
        for (size_t i = 0; i < o.timestamps.size(); i++) {
            if (i) ts += ";";
            ts += std::to_string(o.timestamps[i]);
        }

        f << o.id                                   << "|"
          << dm_detail::escape(o.customerName)       << "|"
          << dm_detail::escape(o.restaurantName)     << "|"
          << o.restaurantId                          << "|"
          << static_cast<int>(o.category)            << "|"
          << o.priority                              << "|"
          << o.prepTime                              << "|"
          << o.deadline                              << "|"
          << o.arrivalTime                           << "|"
          << static_cast<int>(o.status)              << "|"
          << dm_detail::escape(o.riderId)             << "|"
          << dm_detail::escape(o.route)               << "|"
          << hist                                    << "|"
          << ts                                      << "\n";
        f.flush();
    }

    // --------------------------------------------------------
    //  RIDERS
    //  Format: id|name|locX|locY|locName|available|currentLoad|
    //          maxLoad|totalDeliveries|assignedOrders(;-sep)
    // --------------------------------------------------------
    void saveRiders(const std::vector<Rider>& riders) const {
        std::ofstream f(path("riders.dat"), std::ios::trunc);
        if (!f) { std::cerr << "[DataManager] Cannot write riders.dat\n"; return; }

        for (const auto& r : riders) {
            std::string orders;
            for (size_t i = 0; i < r.assignedOrders.size(); i++) {
                if (i) orders += ";";
                orders += std::to_string(r.assignedOrders[i]);
            }
            f << dm_detail::escape(r.id)                << "|"
              << dm_detail::escape(r.name)               << "|"
              << r.currentLocation.x                    << "|"
              << r.currentLocation.y                    << "|"
              << dm_detail::escape(r.currentLocation.name) << "|"
              << (r.available ? 1 : 0)                  << "|"
              << r.currentLoad                          << "|"
              << r.maxLoad                              << "|"
              << r.totalDeliveries                      << "|"
              << orders                                 << "\n";
        }
        f.flush();
    }

    std::vector<Rider> loadRiders() const {
        using namespace dm_detail;
        std::vector<Rider> riders;
        std::ifstream f(path("riders.dat"));
        if (!f) return riders;

        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = split(line);
            if (t.size() < 9) continue;

            Location loc(toDouble(t[2]), toDouble(t[3]), unescape(t[4]));
            Rider r(unescape(t[0]), unescape(t[1]), loc, toInt(t[7]));
            r.available       = (toInt(t[5]) == 1);
            r.currentLoad     = toInt(t[6]);
            r.totalDeliveries = toInt(t[8]);

            if (t.size() > 9 && !t[9].empty()) {
                std::istringstream ss(t[9]);
                std::string s;
                while (std::getline(ss, s, ';'))
                    if (!s.empty()) r.assignedOrders.push_back(toInt(s));
            }
            riders.push_back(r);
        }
        return riders;
    }

    // --------------------------------------------------------
    //  MAP NODES
    //  Format: id|name|x|y
    // --------------------------------------------------------
    void saveMapNodes(const std::vector<GraphNode>& nodes) const {
        std::ofstream f(path("map_nodes.dat"), std::ios::trunc);
        if (!f) { std::cerr << "[DataManager] Cannot write map_nodes.dat\n"; return; }
        for (const auto& n : nodes) {
            f << n.id << "|" << dm_detail::escape(n.name) << "|" << n.x << "|" << n.y << "\n";
        }
        f.flush();
    }

    // --------------------------------------------------------
    //  MAP EDGES
    //  Format: fromId|toId|weight|traffic|blocked
    // --------------------------------------------------------
    void saveMapEdges(const std::vector<GraphNode>& nodes) const {
        std::ofstream f(path("map_edges.dat"), std::ios::trunc);
        if (!f) { std::cerr << "[DataManager] Cannot write map_edges.dat\n"; return; }
        for (const auto& n : nodes) {
            for (const auto& e : n.edges) {
                // Only save one direction to avoid duplicates (from < to)
                // Actually save all — RouteOptimizer handles bidirectionality
                f << n.id        << "|"
                  << e.dest      << "|"
                  << e.weight    << "|"
                  << e.traffic   << "|"
                  << (e.blocked ? 1 : 0) << "\n";
            }
        }
        f.flush();
    }

    struct EdgeRecord { int from, to; double weight, traffic; bool blocked; };

    std::vector<EdgeRecord> loadMapEdges() const {
        using namespace dm_detail;
        std::vector<EdgeRecord> edges;
        std::ifstream f(path("map_edges.dat"));
        if (!f) return edges;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = split(line);
            if (t.size() < 5) continue;
            EdgeRecord e;
            e.from    = toInt(t[0]);
            e.to      = toInt(t[1]);
            e.weight  = toDouble(t[2]);
            e.traffic = toDouble(t[3]);
            e.blocked = (toInt(t[4]) == 1);
            edges.push_back(e);
        }
        return edges;
    }

    struct NodeRecord { int id; std::string name; double x, y; };

    std::vector<NodeRecord> loadMapNodes() const {
        using namespace dm_detail;
        std::vector<NodeRecord> nodes;
        std::ifstream f(path("map_nodes.dat"));
        if (!f) return nodes;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = split(line);
            if (t.size() < 4) continue;
            nodes.push_back({toInt(t[0]), unescape(t[1]), toDouble(t[2]), toDouble(t[3])});
        }
        return nodes;
    }

    // --------------------------------------------------------
    //  HISTORY LOG  (append-only, one entry per line)
    //  Format: orderId|status|timestamp|description
    // --------------------------------------------------------
    void appendHistoryEntry(int orderId, const std::string& status,
                            int timestamp, const std::string& desc) const {
        std::ofstream f(path("history.dat"), std::ios::app);
        if (!f) return;
        f << orderId << "|"
          << dm_detail::escape(status) << "|"
          << timestamp << "|"
          << dm_detail::escape(desc) << "\n";
        f.flush();
    }

    struct HistoryRecord { int orderId, timestamp; std::string status, description; };

    std::vector<HistoryRecord> loadHistory() const {
        using namespace dm_detail;
        std::vector<HistoryRecord> records;
        std::ifstream f(path("history.dat"));
        if (!f) return records;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = split(line);
            if (t.size() < 4) continue;
            records.push_back({toInt(t[0]), toInt(t[2]),
                               unescape(t[1]), unescape(t[3])});
        }
        return records;
    }

    // --------------------------------------------------------
    //  SCHEDULER SNAPSHOT  (pending order IDs only)
    //  Full order data is already in orders.dat.
    //  We just record which IDs are still pending.
    //  Format: orderId per line
    // --------------------------------------------------------
    void saveSchedulerIds(const std::vector<int>& ids) const {
        std::ofstream f(path("scheduler.dat"), std::ios::trunc);
        if (!f) return;
        for (int id : ids) f << id << "\n";
        f.flush();
    }

    std::vector<int> loadSchedulerIds() const {
        std::vector<int> ids;
        std::ifstream f(path("scheduler.dat"));
        if (!f) return ids;
        std::string line;
        while (std::getline(f, line)) {
            if (!line.empty()) {
                try { ids.push_back(std::stoi(line)); } catch (...) {}
            }
        }
        return ids;
    }

    // --------------------------------------------------------
    //  KITCHEN SNAPSHOT
    //  Format: restaurantId|orderId per line (queue order)
    // --------------------------------------------------------
    void saveKitchenQueues(const std::vector<std::pair<int,int>>& entries) const {
        // entries = {restaurantId, orderId} in queue order
        std::ofstream f(path("kitchen.dat"), std::ios::trunc);
        if (!f) return;
        for (auto& e : entries) f << e.first << "|" << e.second << "\n";
        f.flush();
    }

    std::vector<std::pair<int,int>> loadKitchenQueues() const {
        std::vector<std::pair<int,int>> entries;
        std::ifstream f(path("kitchen.dat"));
        if (!f) return entries;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = dm_detail::split(line);
            if (t.size() >= 2)
                entries.push_back({dm_detail::toInt(t[0]), dm_detail::toInt(t[1])});
        }
        return entries;
    }

    // --------------------------------------------------------
    //  RESTAURANTS
    //  Format: id|name|capacity|totalProcessed
    // --------------------------------------------------------
    void saveRestaurants(const std::vector<Restaurant>& restaurants) const {
        std::ofstream f(path("restaurants.dat"), std::ios::trunc);
        if (!f) { std::cerr << "[DataManager] Cannot write restaurants.dat\n"; return; }
        for (const auto& r : restaurants) {
            f << r.id             << "|"
              << dm_detail::escape(r.name) << "|"
              << r.maxCapacity    << "|"
              << r.totalProcessed << "\n";
        }
        f.flush();
    }

    struct RestaurantRecord { int id, capacity, totalProcessed; std::string name; };

    std::vector<RestaurantRecord> loadRestaurants() const {
        using namespace dm_detail;
        std::vector<RestaurantRecord> records;
        std::ifstream f(path("restaurants.dat"));
        if (!f) return records;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = split(line);
            if (t.size() < 4) continue;
            records.push_back({ toInt(t[0]), toInt(t[2]), toInt(t[3]), unescape(t[1]) });
        }
        return records;
    }

    // --------------------------------------------------------
    //  DELIVERY LOG
    //  Format: orderId|riderId|restaurantName|deliveredAt
    // --------------------------------------------------------
    void logDelivery(int orderId, const std::string& riderId,
                     const std::string& restaurantName, int deliveredAt) const {
        std::ofstream f(path("deliveries.dat"), std::ios::app);
        if (!f) return;
        f << orderId << "|"
          << dm_detail::escape(riderId)        << "|"
          << dm_detail::escape(restaurantName) << "|"
          << deliveredAt << "\n";
        f.flush();
    }

    struct DeliveryRecord { int orderId, deliveredAt; std::string riderId, restaurantName; };

    std::vector<DeliveryRecord> loadDeliveries() const {
        using namespace dm_detail;
        std::vector<DeliveryRecord> recs;
        std::ifstream f(path("deliveries.dat"));
        if (!f) return recs;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = split(line);
            if (t.size() < 4) continue;
            recs.push_back({ toInt(t[0]), toInt(t[3]), unescape(t[1]), unescape(t[2]) });
        }
        return recs;
    }

    // --------------------------------------------------------
    //  SIMULATION EVENTS LOG
    //  Format: timestamp|eventType|description
    // --------------------------------------------------------
    void logEvent(int timestamp, const std::string& eventType,
                  const std::string& description) const {
        std::ofstream f(path("events.dat"), std::ios::app);
        if (!f) return;
        f << timestamp << "|"
          << dm_detail::escape(eventType)   << "|"
          << dm_detail::escape(description) << "\n";
        f.flush();
    }

    struct EventRecord { int timestamp; std::string eventType, description; };

    std::vector<EventRecord> loadEvents() const {
        using namespace dm_detail;
        std::vector<EventRecord> recs;
        std::ifstream f(path("events.dat"));
        if (!f) return recs;
        std::string line;
        while (std::getline(f, line)) {
            if (line.empty()) continue;
            auto t = split(line);
            if (t.size() < 3) continue;
            recs.push_back({ toInt(t[0]), unescape(t[1]), unescape(t[2]) });
        }
        return recs;
    }

    // --------------------------------------------------------
    //  BACKUP — copy all dat files to data/backup/
    // --------------------------------------------------------
    void createBackup() const {
        std::string backupDir = dataDir + "/backup";
        MKDIR(backupDir.c_str());
        const std::string files[] = {
            "orders.dat","riders.dat","scheduler.dat","kitchen.dat","history.dat",
            "map_nodes.dat","map_edges.dat","meta.dat",
            "restaurants.dat","deliveries.dat","events.dat"
        };
        int copied = 0;
        for (const auto& fn : files) {
            std::ifstream src(path(fn), std::ios::binary);
            if (!src) continue;
            std::ofstream dst(backupDir + "/" + fn, std::ios::trunc | std::ios::binary);
            if (!dst) continue;
            dst << src.rdbuf();
            copied++;
        }
        std::cout << "  [Backup] " << copied << " files copied to " << backupDir << "/\n";
    }

    // --------------------------------------------------------
    //  EXPORT to human-readable report.txt
    // --------------------------------------------------------
    void exportReport(const std::vector<Order>& orders, int simTime) const {
        std::ofstream f(path("report.txt"), std::ios::trunc);
        if (!f) { std::cerr << "[DataManager] Cannot write report.txt\n"; return; }

        f << "==========================================================\n";
        f << " FoodExpress -- System Report\n";
        f << " Simulation Time: " << simTime << " minutes\n";
        f << " Total Orders:    " << orders.size() << "\n";
        f << "==========================================================\n\n";

        std::map<std::string,int> statusCount;
        for (const auto& o : orders) statusCount[statusToString(o.status)]++;
        f << "ORDER STATUS BREAKDOWN:\n";
        for (auto& p : statusCount)
            f << "  " << std::left << std::setw(14) << p.first << ": " << p.second << "\n";
        f << "\n";

        int vip=0, premium=0, regular=0;
        for (const auto& o : orders) {
            if      (o.category == CustomerCategory::VIP)     vip++;
            else if (o.category == CustomerCategory::PREMIUM) premium++;
            else                                              regular++;
        }
        f << "CUSTOMER CATEGORIES:\n";
        f << "  VIP:     " << vip     << "\n";
        f << "  PREMIUM: " << premium << "\n";
        f << "  REGULAR: " << regular << "\n\n";

        f << "FULL ORDER LIST:\n";
        f << std::left
          << std::setw(6)  << "ID"     << std::setw(18) << "Customer"
          << std::setw(18) << "Restaurant" << std::setw(10) << "Category"
          << std::setw(9)  << "Priority"  << std::setw(12) << "Status"
          << std::setw(8)  << "Rider"  << "\n";
        f << std::string(81,'-') << "\n";
        for (const auto& o : orders) {
            f << std::left
              << std::setw(6)  << o.id
              << std::setw(18) << o.customerName.substr(0,17)
              << std::setw(18) << o.restaurantName.substr(0,17)
              << std::setw(10) << categoryToString(o.category)
              << std::setw(9)  << o.priority
              << std::setw(12) << statusToString(o.status)
              << std::setw(8)  << (o.riderId.empty() ? "N/A" : o.riderId) << "\n";
        }

        auto history = loadHistory();
        if (!history.empty()) {
            f << "\nTRANSACTION HISTORY (" << history.size() << " entries):\n";
            f << std::left << std::setw(8) << "OrderID" << std::setw(14) << "Status"
              << std::setw(10) << "Time" << "Description\n";
            f << std::string(60,'-') << "\n";
            for (const auto& r : history)
                f << std::left << std::setw(8) << r.orderId << std::setw(14) << r.status
                  << std::setw(10) << r.timestamp << r.description << "\n";
        }

        auto deliveries = loadDeliveries();
        if (!deliveries.empty()) {
            f << "\nCOMPLETED DELIVERIES (" << deliveries.size() << "):\n";
            for (const auto& d : deliveries)
                f << "  Order #" << d.orderId << "  Rider: " << d.riderId
                  << "  From: " << d.restaurantName << "  At t=" << d.deliveredAt << "\n";
        }

        auto events = loadEvents();
        if (!events.empty()) {
            f << "\nSIMULATION EVENTS (" << events.size() << "):\n";
            for (const auto& e : events)
                f << "  t=" << e.timestamp << "  [" << e.eventType << "]  " << e.description << "\n";
        }

        f.flush();
        std::cout << "  [Export] Report written to " << path("report.txt") << "\n";
    }

    // --------------------------------------------------------
    //  LIST all data files with sizes
    // --------------------------------------------------------
    void listDataFiles() const {
        const std::string files[] = {
            "orders.dat","riders.dat","scheduler.dat","kitchen.dat","history.dat",
            "map_nodes.dat","map_edges.dat","meta.dat",
            "restaurants.dat","deliveries.dat","events.dat","report.txt"
        };
        std::cout << "\n  Data files in ./" << dataDir << "/\n";
        std::cout << "  " << std::string(44,'-') << "\n";
        std::cout << "  " << std::left << std::setw(22) << "File"
                  << std::setw(12) << "Size" << "Status\n";
        std::cout << "  " << std::string(44,'-') << "\n";
        for (const auto& fn : files) {
            std::ifstream chk(path(fn), std::ios::ate | std::ios::binary);
            if (chk) {
                long sz = (long)chk.tellg();
                std::cout << "  " << std::left << std::setw(22) << fn
                          << std::setw(12) << (std::to_string(sz) + " B") << "OK\n";
            } else {
                std::cout << "  " << std::left << std::setw(22) << fn
                          << std::setw(12) << "-" << "not found\n";
            }
        }
    }

    // --------------------------------------------------------
    //  Utility: check if any save file exists (first-run detect)
    // --------------------------------------------------------
    bool hasSavedData() const {
        std::ifstream f(path("meta.dat"));
        return f.good();
    }

    // --------------------------------------------------------
    //  Print a status line after every save
    // --------------------------------------------------------
    void printSaveConfirmation(const std::string& what) const {
        std::cout << "  [Saved] " << what << " -> " << dataDir << "/\n";
    }
};
