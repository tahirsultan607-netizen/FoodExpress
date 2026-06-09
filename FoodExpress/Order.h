#pragma once
#include <string>
#include <vector>

enum class OrderStatus {
    PLACED, ACCEPTED, QUEUED, PREPARED, ASSIGNED, PICKED, DELIVERED, DELAYED, CANCELLED, REROUTED
};

enum class CustomerCategory {
    VIP, PREMIUM, REGULAR
};

std::string statusToString(OrderStatus s);
std::string categoryToString(CustomerCategory c);
OrderStatus stringToStatus(const std::string& s);

struct Order {
    int id;
    std::string customerName;
    std::string restaurantName;
    int restaurantId;
    CustomerCategory category;
    int priority;           // 1 (highest) to 10 (lowest), VIP auto-boost
    int prepTime;           // minutes
    int deadline;           // minutes from now
    int arrivalTime;        // simulation time when order arrived
    OrderStatus status;
    std::string riderId;
    std::string route;
    std::vector<std::string> stateHistory;
    std::vector<int> timestamps;

    Order() : id(0), restaurantId(0), category(CustomerCategory::REGULAR),
              priority(5), prepTime(10), deadline(30), arrivalTime(0),
              status(OrderStatus::PLACED), riderId("") {}

    void addStateTransition(OrderStatus newStatus, int time) {
        status = newStatus;
        stateHistory.push_back(statusToString(newStatus));
        timestamps.push_back(time);
    }
};
