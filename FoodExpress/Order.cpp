#include "Order.h"

std::string statusToString(OrderStatus s) {
    switch(s) {
        case OrderStatus::PLACED:    return "PLACED";
        case OrderStatus::ACCEPTED:  return "ACCEPTED";
        case OrderStatus::QUEUED:    return "QUEUED";
        case OrderStatus::PREPARED:  return "PREPARED";
        case OrderStatus::ASSIGNED:  return "ASSIGNED";
        case OrderStatus::PICKED:    return "PICKED";
        case OrderStatus::DELIVERED: return "DELIVERED";
        case OrderStatus::DELAYED:   return "DELAYED";
        case OrderStatus::CANCELLED: return "CANCELLED";
        case OrderStatus::REROUTED:  return "REROUTED";
        default: return "UNKNOWN";
    }
}

std::string categoryToString(CustomerCategory c) {
    switch(c) {
        case CustomerCategory::VIP:     return "VIP";
        case CustomerCategory::PREMIUM: return "PREMIUM";
        case CustomerCategory::REGULAR: return "REGULAR";
        default: return "REGULAR";
    }
}

OrderStatus stringToStatus(const std::string& s) {
    if (s == "PLACED")    return OrderStatus::PLACED;
    if (s == "ACCEPTED")  return OrderStatus::ACCEPTED;
    if (s == "QUEUED")    return OrderStatus::QUEUED;
    if (s == "PREPARED")  return OrderStatus::PREPARED;
    if (s == "ASSIGNED")  return OrderStatus::ASSIGNED;
    if (s == "PICKED")    return OrderStatus::PICKED;
    if (s == "DELIVERED") return OrderStatus::DELIVERED;
    if (s == "DELAYED")   return OrderStatus::DELAYED;
    if (s == "CANCELLED") return OrderStatus::CANCELLED;
    if (s == "REROUTED")  return OrderStatus::REROUTED;
    return OrderStatus::PLACED;
}
