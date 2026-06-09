#pragma once
#include <vector>
#include <string>
#include <iostream>
#include <iomanip>
#include <limits>
#include <stdexcept>

// Adjacency List Graph with Dijkstra's shortest path
// Justification: Adjacency list O(V+E) space (better than matrix for sparse city maps)
//                Dijkstra O((V+E) log V) with min-heap — optimal for non-negative weights
//                Supports dynamic edge blocking for rerouting

struct Edge {
    int dest;
    double weight;   // distance in km
    double traffic;  // traffic multiplier (1.0 = normal, >1 = congested)
    bool blocked;

    Edge(int d, double w, double t=1.0, bool b=false)
        : dest(d), weight(w), traffic(t), blocked(b) {}

    double effectiveWeight() const { return blocked ? 1e9 : weight * traffic; }
};

struct GraphNode {
    int id;
    std::string name;
    double x, y;
    std::vector<Edge> edges;

    GraphNode(int id, const std::string& name, double x=0, double y=0)
        : id(id), name(name), x(x), y(y) {}
};

// Simple min-heap node for Dijkstra
struct DijkNode {
    double dist;
    int vertex;
    bool operator>(const DijkNode& o) const { return dist > o.dist; }
};

// Manual min-heap for Dijkstra (no STL priority_queue)
class MinHeap {
    std::vector<DijkNode> data;

    void heapifyUp(int i) {
        while (i > 0) {
            int p = (i-1)/2;
            if (data[p] > data[i]) { std::swap(data[p], data[i]); i = p; }
            else break;
        }
    }
    void heapifyDown(int i) {
        int n = data.size();
        while (true) {
            int smallest = i, l = 2*i+1, r = 2*i+2;
            if (l < n && data[l] > data[smallest] == false && data[smallest] > data[l]) smallest = l;
            if (r < n && data[r] > data[smallest] == false && data[smallest] > data[r]) smallest = r;
            if (smallest == i) break;
            std::swap(data[i], data[smallest]);
            i = smallest;
        }
    }
public:
    void push(DijkNode n) { data.push_back(n); heapifyUp(data.size()-1); }
    DijkNode pop() {
        DijkNode top = data[0];
        data[0] = data.back(); data.pop_back();
        if (!data.empty()) heapifyDown(0);
        return top;
    }
    bool empty() const { return data.empty(); }
};

struct PathResult {
    std::vector<int> path;
    double totalDistance;
    double totalCost;
    bool found;

    PathResult() : totalDistance(0), totalCost(0), found(false) {}
};

class RouteOptimizer {
private:
    std::vector<GraphNode> nodes;
    double costPerKm;

    int findNodeIdx(int id) const {
        for (int i = 0; i < (int)nodes.size(); i++)
            if (nodes[i].id == id) return i;
        return -1;
    }

public:
    RouteOptimizer(double costPerKm = 5.0) : costPerKm(costPerKm) {}

    void addLocation(int id, const std::string& name, double x=0, double y=0) {
        nodes.emplace_back(id, name, x, y);
    }

    void addRoad(int fromId, int toId, double dist, double traffic=1.0, bool bidirectional=true) {
        int fi = findNodeIdx(fromId), ti = findNodeIdx(toId);
        if (fi == -1 || ti == -1) { std::cout << "Invalid node IDs\n"; return; }
        // Avoid duplicate edges
        for (auto& e : nodes[fi].edges)
            if (e.dest == toId) { e.weight = dist; e.traffic = traffic; return; }
        nodes[fi].edges.emplace_back(toId, dist, traffic);
        if (bidirectional) {
            for (auto& e : nodes[ti].edges)
                if (e.dest == fromId) { e.weight = dist; e.traffic = traffic; return; }
            nodes[ti].edges.emplace_back(fromId, dist, traffic);
        }
    }

    // Block/unblock a road (for rerouting simulation)
    void setRoadBlocked(int fromId, int toId, bool blocked) {
        int fi = findNodeIdx(fromId);
        if (fi == -1) return;
        for (auto& e : nodes[fi].edges)
            if (e.dest == toId) { e.blocked = blocked; break; }
    }

    void setTraffic(int fromId, int toId, double trafficFactor) {
        int fi = findNodeIdx(fromId);
        if (fi == -1) return;
        for (auto& e : nodes[fi].edges)
            if (e.dest == toId) { e.traffic = trafficFactor; break; }
    }

    // Dijkstra's shortest path — O((V+E) log V)
    PathResult shortestPath(int srcId, int destId) const {
        PathResult result;
        int n = nodes.size();
        if (n == 0) return result;

        int si = findNodeIdx(srcId), di = findNodeIdx(destId);
        if (si == -1 || di == -1) return result;

        std::vector<double> dist(n, std::numeric_limits<double>::infinity());
        std::vector<int> prev(n, -1);
        std::vector<bool> visited(n, false);
        dist[si] = 0;

        MinHeap pq;
        pq.push({0.0, si});

        while (!pq.empty()) {
            DijkNode curr = pq.pop();
            int u = curr.vertex;
            if (visited[u]) continue;
            visited[u] = true;

            for (const auto& edge : nodes[u].edges) {
                int vi = findNodeIdx(edge.dest);
                if (vi == -1 || visited[vi]) continue;
                double newDist = dist[u] + edge.effectiveWeight();
                if (newDist < dist[vi]) {
                    dist[vi] = newDist;
                    prev[vi] = u;
                    pq.push({newDist, vi});
                }
            }
        }

        if (dist[di] == std::numeric_limits<double>::infinity()) return result;

        // Reconstruct path
        result.found = true;
        result.totalDistance = dist[di];
        result.totalCost = dist[di] * costPerKm;
        int cur = di;
        while (cur != -1) {
            result.path.insert(result.path.begin(), nodes[cur].id);
            cur = prev[cur];
        }
        return result;
    }

    void displayPath(const PathResult& r) const {
        if (!r.found) { std::cout << "  No path found.\n"; return; }
        std::cout << "  Route: ";
        for (int i = 0; i < (int)r.path.size(); i++) {
            int idx = findNodeIdx(r.path[i]);
            std::cout << (idx != -1 ? nodes[idx].name : "?");
            if (i < (int)r.path.size()-1) std::cout << " → ";
        }
        std::cout << "\n  Total Distance: " << std::fixed << std::setprecision(2) << r.totalDistance << " km"
                  << " | Delivery Cost: PKR " << r.totalCost << "\n";
    }

    // Compare two routes
    void compareRoutes(int src, int dest, int altSrc, int altDest) {
        std::cout << "[Route] Comparing routes:\n";
        auto r1 = shortestPath(src, dest);
        auto r2 = shortestPath(altSrc, altDest);
        std::cout << "Route A: "; displayPath(r1);
        std::cout << "Route B: "; displayPath(r2);
        if (r1.found && r2.found) {
            if (r1.totalDistance < r2.totalDistance)
                std::cout << "  ✓ Route A is shorter by " << std::fixed << std::setprecision(2)
                          << (r2.totalDistance - r1.totalDistance) << " km\n";
            else
                std::cout << "  ✓ Route B is shorter by " << std::fixed << std::setprecision(2)
                          << (r1.totalDistance - r2.totalDistance) << " km\n";
        }
    }

    void displayMap() const {
        std::cout << "\n" << std::string(55, '=') << "\n";
        std::cout << " CITY MAP\n";
        std::cout << std::string(55, '=') << "\n";
        std::cout << std::left << std::setw(5) << "ID" << std::setw(20) << "Location"
                  << std::setw(8) << "X" << std::setw(8) << "Y" << "Connections\n";
        std::cout << std::string(55, '-') << "\n";
        for (const auto& n : nodes) {
            std::cout << std::left << std::setw(5) << n.id << std::setw(20) << n.name
                      << std::setw(8) << n.x << std::setw(8) << n.y;
            for (const auto& e : n.edges) {
                int idx = findNodeIdx(e.dest);
                std::string name = (idx != -1) ? nodes[idx].name : std::to_string(e.dest);
                std::cout << name << "(" << std::fixed << std::setprecision(1) << e.weight << "km";
                if (e.blocked) std::cout << ",BLOCKED";
                else if (e.traffic > 1.0) std::cout << ",x" << e.traffic;
                std::cout << ") ";
            }
            std::cout << "\n";
        }
    }

    int nodeCount() const { return nodes.size(); }
    const std::vector<GraphNode>& getNodes() const { return nodes; }
    GraphNode* getNodeById(int id) {
        int idx = findNodeIdx(id);
        return (idx != -1) ? &nodes[idx] : nullptr;
    }

    // Used by DataManager loader — adds a directed edge with all fields
    void addRoadDirect(int fromId, int toId, double dist,
                       double traffic, bool blocked) {
        int fi = findNodeIdx(fromId), ti = findNodeIdx(toId);
        if (fi == -1 || ti == -1) return;
        // Avoid duplicate edges on reload
        for (auto& e : nodes[fi].edges)
            if (e.dest == toId) { e.weight = dist; e.traffic = traffic; e.blocked = blocked; return; }
        nodes[fi].edges.emplace_back(toId, dist, traffic, blocked);
    }
};
