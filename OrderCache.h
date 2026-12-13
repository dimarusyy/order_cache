#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class Order
{

public:

    // do not alter signature of this constructor
    Order(const std::string& ordId, const std::string& secId, const std::string& side, const unsigned int qty, const std::string& user,
          const std::string& company)
        : m_orderId(ordId), m_securityId(secId), m_side(side), m_qty(qty), m_user(user), m_company(company)
    {
    }

    // [DR] : [[nodiscard]], noexcept, return by ref for prvalue/xvalue
    // 
    // do not alter these accessor methods 
    std::string orderId() const { return m_orderId; }
    std::string securityId() const { return m_securityId; }
    std::string side() const { return m_side; }
    std::string user() const { return m_user; }
    std::string company() const { return m_company; }
    unsigned int qty() const { return m_qty; }

private:

    // use the below to hold the order data
    // do not remove the these member variables  
    std::string m_orderId;     // unique order id
    std::string m_securityId;  // security identifier
    std::string m_side;        // side of the order, eg Buy or Sell
    unsigned int m_qty;        // qty for this order
    std::string m_user;        // user name who owns this order
    std::string m_company;     // company for user

};


// Provide an implementation for the OrderCacheInterface interface class.
// Your implementation class should hold all relevant data structures you think
// are needed. 
class OrderCacheInterface
{

public:

    // implement the 6 methods below, do not alter signatures

    // add order to the cache
    virtual void addOrder(Order order) = 0;

    // remove order with this unique order id from the cache
    virtual void cancelOrder(const std::string& orderId) = 0;

    // remove all orders in the cache for this user
    virtual void cancelOrdersForUser(const std::string& user) = 0;

    // remove all orders in the cache for this security with qty >= minQty
    virtual void cancelOrdersForSecIdWithMinimumQty(const std::string& securityId, unsigned int minQty) = 0;

    // return the total qty that can match for the security id
    [[nodiscard]]
    virtual unsigned int getMatchingSizeForSecurity(const std::string& securityId) = 0; // [DR] : should be const method

    // return all orders in cache in a vector
    virtual std::vector<Order> getAllOrders() const = 0;

};


// In-memory order cache.
// 
// Details:
// 1. Not thread-safe
// 2. Declared as non-final as pure virtual interface class is provided
// 3. Used 2 indexes (orders by secId, secId by buy/sell aggregated sum)
//
// TODO : 
// 1) add logger
// 2) thread-safety if necessary
// 3) API cleanup (cont, noexcept, attributes, better error handling)
// 
// Optimizations : 
// 1) use GUID instead of std::string for securityId
// 2) consider using sharding if too much orders are passed
// 3) consider marking orders as deleted instead of erasing from set/hash and do delayed cleanup
//
class OrderCache 
    : public OrderCacheInterface
{

    struct AggBuySell
    {
        std::unordered_map<std::string, uint64_t>   buyByCompany;
        std::unordered_map<std::string, uint64_t>   sellByCompany;
    };

    std::unordered_map<std::string, Order>                              m_cachedOrders;
    
    // indexes
    std::unordered_map<std::string, std::unordered_set<std::string>>    m_secIdOrders;
    std::unordered_map<std::string, AggBuySell>                         m_secIdAggBuySell;

public:

    OrderCache() = default;

public:

    OrderCache(const OrderCache&) = delete;
    OrderCache& operator=(const OrderCache&) = delete;
    OrderCache(OrderCache&&) = delete;
    OrderCache& operator=(OrderCache&&) = delete;

public:

    void addOrder(Order order) override;
    void cancelOrder(const std::string& orderId) override;
    void cancelOrdersForUser(const std::string& user) override;
    void cancelOrdersForSecIdWithMinimumQty(const std::string& securityId, unsigned int minQty) override;

    [[nodiscard]]
    unsigned int getMatchingSizeForSecurity(const std::string& securityId) override;

    [[nodiscard]]
    std::vector<Order> getAllOrders() const override;

private:

    void addToIndexes(const Order& order);
    void removeFromIndexes(const Order& order);
};
