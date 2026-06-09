#pragma once
#include "Order.h"
#include <vector>
#include <string>
#include <iostream>
#include <iomanip>
#include <functional>

// ============================================================
// Custom Hash Table for O(1) average lookup by Order ID
// Justification: O(1) avg insert/search/delete — fastest for ID-based lookup
//                Open addressing with linear probing for cache efficiency
// ============================================================
template<typename V>
class HashTable {
private:
    struct Slot {
        int key;
        V value;
        bool occupied;
        bool deleted;
        Slot() : key(0), occupied(false), deleted(false) {}
    };

    std::vector<Slot> table;
    int capacity;
    int count;

    int hash(int key) const { return ((key * 2654435761U) % capacity); }

    void rehash() {
        std::vector<Slot> old = table;
        capacity *= 2;
        table.assign(capacity, Slot());
        count = 0;
        for (const auto& s : old)
            if (s.occupied && !s.deleted) insert(s.key, s.value);
    }

public:
    HashTable(int cap = 64) : capacity(cap), count(0), table(cap) {}

    // O(1) average
    void insert(int key, const V& val) {
        if ((float)count/capacity > 0.7f) rehash();
        int idx = hash(key);
        while (table[idx].occupied && !table[idx].deleted && table[idx].key != key)
            idx = (idx + 1) % capacity;
        table[idx].key = key;
        table[idx].value = val;
        if (!table[idx].occupied || table[idx].deleted) count++;
        table[idx].occupied = true;
        table[idx].deleted = false;
    }

    // O(1) average
    V* search(int key) {
        int idx = hash(key);
        int start = idx;
        while (table[idx].occupied) {
            if (!table[idx].deleted && table[idx].key == key) return &table[idx].value;
            idx = (idx + 1) % capacity;
            if (idx == start) break;
        }
        return nullptr;
    }

    // O(1) average soft delete
    bool remove(int key) {
        int idx = hash(key);
        int start = idx;
        while (table[idx].occupied) {
            if (!table[idx].deleted && table[idx].key == key) {
                table[idx].deleted = true;
                count--;
                return true;
            }
            idx = (idx + 1) % capacity;
            if (idx == start) break;
        }
        return false;
    }

    int size() const { return count; }

    std::vector<V> getAllValues() const {
        std::vector<V> result;
        for (const auto& s : table)
            if (s.occupied && !s.deleted) result.push_back(s.value);
        return result;
    }
};

// ============================================================
// Custom BST for sorted order retrieval by priority or deadline
// Justification: O(log n) avg insert/search, O(n) sorted traversal
//                Enables range queries (e.g. "all orders with deadline < 20")
// ============================================================
struct BSTNode {
    int key;     // priority or deadline
    int orderId;
    BSTNode* left;
    BSTNode* right;
    BSTNode(int k, int oid) : key(k), orderId(oid), left(nullptr), right(nullptr) {}
};

class OrderBST {
private:
    BSTNode* root;

    BSTNode* insert(BSTNode* node, int key, int orderId) {
        if (!node) return new BSTNode(key, orderId);
        if (key <= node->key) node->left = insert(node->left, key, orderId);
        else node->right = insert(node->right, key, orderId);
        return node;
    }

    void inorder(BSTNode* node, std::vector<int>& result) const {
        if (!node) return;
        inorder(node->left, result);
        result.push_back(node->orderId);
        inorder(node->right, result);
    }

    void rangeQuery(BSTNode* node, int lo, int hi, std::vector<int>& result) const {
        if (!node) return;
        if (node->key >= lo) rangeQuery(node->left, lo, hi, result);
        if (node->key >= lo && node->key <= hi) result.push_back(node->orderId);
        if (node->key <= hi) rangeQuery(node->right, lo, hi, result);
    }

    BSTNode* findMin(BSTNode* node) const {
        while (node->left) node = node->left;
        return node;
    }

    BSTNode* remove(BSTNode* node, int key, int orderId) {
        if (!node) return nullptr;
        if (key < node->key) node->left = remove(node->left, key, orderId);
        else if (key > node->key) node->right = remove(node->right, key, orderId);
        else {
            if (node->orderId == orderId) {
                if (!node->left) { BSTNode* r = node->right; delete node; return r; }
                if (!node->right) { BSTNode* l = node->left; delete node; return l; }
                BSTNode* minRight = findMin(node->right);
                node->key = minRight->key;
                node->orderId = minRight->orderId;
                node->right = remove(node->right, minRight->key, minRight->orderId);
            } else {
                node->left = remove(node->left, key, orderId);
                node->right = remove(node->right, key, orderId);
            }
        }
        return node;
    }

    void destroyTree(BSTNode* node) {
        if (!node) return;
        destroyTree(node->left);
        destroyTree(node->right);
        delete node;
    }

public:
    OrderBST() : root(nullptr) {}
    ~OrderBST() { destroyTree(root); }

    void insert(int key, int orderId) { root = insert(root, key, orderId); }
    void remove(int key, int orderId) { root = remove(root, key, orderId); }

    // Returns order IDs sorted by key
    std::vector<int> getSorted() const {
        std::vector<int> result;
        inorder(root, result);
        return result;
    }

    // Range query: orders with key in [lo, hi]
    std::vector<int> getRange(int lo, int hi) const {
        std::vector<int> result;
        rangeQuery(root, lo, hi, result);
        return result;
    }
};

// ============================================================
// Search Engine combining HashTable (ID lookup) + BST (sorted)
// + Linear scan for complex filters
// ============================================================
class SearchEngine {
private:
    HashTable<Order> orderTable;
    OrderBST priorityBST;     // indexed by priority
    OrderBST deadlineBST;     // indexed by deadline

public:
    SearchEngine() {}

    void indexOrder(const Order& order) {
        orderTable.insert(order.id, order);
        priorityBST.insert(order.priority, order.id);
        deadlineBST.insert(order.deadline, order.id);
    }

    void updateOrder(const Order& order) {
        Order* existing = orderTable.search(order.id);
        if (existing) {
            priorityBST.remove(existing->priority, order.id);
            deadlineBST.remove(existing->deadline, order.id);
        }
        indexOrder(order);
    }

    void removeOrder(int orderId) {
        Order* o = orderTable.search(orderId);
        if (o) {
            priorityBST.remove(o->priority, orderId);
            deadlineBST.remove(o->deadline, orderId);
            orderTable.remove(orderId);
        }
    }

    // O(1) avg lookup by ID
    Order* findById(int id) { return orderTable.search(id); }

    // O(n) filtered search by customer name (substring)
    std::vector<Order> searchByCustomer(const std::string& name) {
        std::vector<Order> result;
        for (const auto& o : orderTable.getAllValues()) {
            if (o.customerName.find(name) != std::string::npos)
                result.push_back(o);
        }
        return result;
    }

    // O(n) filter by restaurant
    std::vector<Order> searchByRestaurant(const std::string& restaurant) {
        std::vector<Order> result;
        for (const auto& o : orderTable.getAllValues()) {
            if (o.restaurantName.find(restaurant) != std::string::npos)
                result.push_back(o);
        }
        return result;
    }

    // O(n) filter by status
    std::vector<Order> searchByStatus(OrderStatus status) {
        std::vector<Order> result;
        for (const auto& o : orderTable.getAllValues())
            if (o.status == status) result.push_back(o);
        return result;
    }

    // O(n) filter by category
    std::vector<Order> searchByCategory(CustomerCategory cat) {
        std::vector<Order> result;
        for (const auto& o : orderTable.getAllValues())
            if (o.category == cat) result.push_back(o);
        return result;
    }

    // O(log n + k) BST range query by deadline
    std::vector<Order> getOrdersByDeadlineRange(int lo, int hi) {
        std::vector<Order> result;
        for (int id : deadlineBST.getRange(lo, hi)) {
            Order* o = orderTable.search(id);
            if (o) result.push_back(*o);
        }
        return result;
    }

    // Get all orders sorted by priority (BST inorder)
    std::vector<Order> getAllSortedByPriority() {
        std::vector<Order> result;
        for (int id : priorityBST.getSorted()) {
            Order* o = orderTable.search(id);
            if (o) result.push_back(*o);
        }
        return result;
    }

    void printOrders(const std::vector<Order>& orders) const {
        if (orders.empty()) { std::cout << "  No results found.\n"; return; }
        std::cout << std::left
                  << std::setw(6)  << "ID"
                  << std::setw(15) << "Customer"
                  << std::setw(18) << "Restaurant"
                  << std::setw(10) << "Category"
                  << std::setw(9)  << "Priority"
                  << std::setw(12) << "Status"
                  << std::setw(8)  << "Rider" << "\n";
        std::cout << std::string(78, '-') << "\n";
        for (const auto& o : orders) {
            std::cout << std::left
                      << std::setw(6)  << o.id
                      << std::setw(15) << o.customerName.substr(0,14)
                      << std::setw(18) << o.restaurantName.substr(0,17)
                      << std::setw(10) << categoryToString(o.category)
                      << std::setw(9)  << o.priority
                      << std::setw(12) << statusToString(o.status)
                      << std::setw(8)  << (o.riderId.empty() ? "N/A" : o.riderId) << "\n";
        }
    }

    int totalIndexed() const { return orderTable.size(); }

    // Returns all indexed orders (used by DataManager to save)
    std::vector<Order> getAllValues() const {
        return orderTable.getAllValues();
    }
};
