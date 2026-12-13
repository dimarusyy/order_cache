#include <algorithm>
#include <limits>
#include <ranges>
#include <stdexcept>
#include <utility>

#include "OrderCache.h"

namespace
{

    [[nodiscard]]
    bool isBuy(const Order& order) 
    { 
        return order.side() == "Buy"; 
    }

    [[nodiscard]]
    bool isSell(const Order& order) 
    {
        return order.side() == "Sell"; 
    }

} // namespace

void OrderCache::addOrder(Order order)
{
    // validate if adding the correct Order
    const auto id = order.orderId();
    if (m_cachedOrders.find(id) != end(m_cachedOrders))
    {
        throw std::invalid_argument("Duplicate orderId: " + id);
    }

    // add Order to cache
    auto [orderIt, rc] = m_cachedOrders.emplace(id, std::move(order));
    if (!rc)
    {
        throw std::runtime_error("Order is not added: " + id);
    }

    // updated indexes
    addToIndexes(orderIt->second);
}

void OrderCache::cancelOrder(const std::string& orderId)
{
    const auto orderIt = m_cachedOrders.find(orderId);
    if (orderIt != end(m_cachedOrders))
    {
        removeFromIndexes(orderIt->second);
        m_cachedOrders.erase(orderIt);
    }
}

void OrderCache::cancelOrdersForUser(const std::string& user)
{
    auto ordersToCancel = m_cachedOrders
        | std::views::values
        | std::views::filter([&user](const auto& order) { return order.user() == user; });

    std::ranges::for_each(ordersToCancel, [this](const auto& order) { removeFromIndexes(order); });
    std::erase_if(m_cachedOrders, [&user](const auto& entry) { return entry.second.user() == user; });
}

void OrderCache::cancelOrdersForSecIdWithMinimumQty(const std::string& securityId, unsigned int minQty)
{
    // check if matches any securityId
    const auto ordersBySecurityId = m_secIdOrders.find(securityId);
    if (ordersBySecurityId == end(m_secIdOrders))
    {
        // TODO : debug log to report secId is not found
        return;
    }

    std::vector<std::string> idsToCancel;
    for (auto&& id : ordersBySecurityId->second)
    {
        const auto entry = m_cachedOrders.find(id);
        if (entry != end(m_cachedOrders) && entry->second.qty() >= minQty)
        {
            idsToCancel.push_back(id);
        }
    }
    std::ranges::for_each(idsToCancel, [this](const auto& id) { cancelOrder(id); });
}

unsigned int OrderCache::getMatchingSizeForSecurity(const std::string& securityId)
{
    // check if securityId is added
    const auto it = m_secIdAggBuySell.find(securityId);
    if (it == end(m_secIdAggBuySell))
    {
        // TODO : debug log to report secId is missing
        return 0;
    }

    // accumulate total Buy/Sell and return min
    const auto& aggBuySell = it->second;
    uint64_t totalBuy{0};
    uint64_t totalSell{0};
    
    // keeps max value of buy/sell for specific across all orders for secId
    uint64_t maxCombined{0};

    for (auto&& [company, qty] : aggBuySell.buyByCompany)
    {
        totalBuy += qty;

        // find heaviest sum
        const auto sellIt = aggBuySell.sellByCompany.find(company);
        if (sellIt != end(aggBuySell.sellByCompany))
            maxCombined = std::max(maxCombined, qty + sellIt->second);
        else
            maxCombined = std::max(maxCombined, qty);
    }

    for (auto&& [company, qty] : aggBuySell.sellByCompany)
    {
        totalSell += qty;
        
        // find heaviest sum (company is only "Sell"ing ?)
        if (!aggBuySell.buyByCompany.contains(company))
        {
            maxCombined = std::max(maxCombined, qty);
        }
    }

    const auto matched = std::min({totalBuy, totalSell, totalBuy + totalSell - maxCombined});

    // handle potential unsigned int overflow
    return static_cast<unsigned int>(std::min<uint64_t>(matched, std::numeric_limits<unsigned int>::max()));
}

std::vector<Order> OrderCache::getAllOrders() const
{
    const auto values = m_cachedOrders | std::views::values;
    return {begin(values), end(values)};
}

void OrderCache::addToIndexes(const Order& order)
{
    auto [_, rc] = m_secIdOrders[order.securityId()].insert(order.orderId());
    if (!rc)
    {
        throw std::runtime_error("Failed to update index for Order id:" + order.orderId());
    }

    if (isBuy(order))
    {
        m_secIdAggBuySell[order.securityId()].buyByCompany[order.company()] += order.qty();
    }
    else if (isSell(order))
    {
        m_secIdAggBuySell[order.securityId()].sellByCompany[order.company()] += order.qty();
    }
}

void OrderCache::removeFromIndexes(const Order& order)
{
    // update index (secId, orderId) index
    {
        const auto it = m_secIdOrders.find(order.securityId());
        if (it != end(m_secIdOrders) && it->second.erase(order.orderId()) && it->second.empty())
        {
            m_secIdOrders.erase(it);
        }
    }

    // update aggregated (orderId, buy/sell) index
    const auto secBuySell = m_secIdAggBuySell.find(order.securityId());
    if (secBuySell == end(m_secIdAggBuySell))
    {
        return;
    }

    const bool buy = isBuy(order);
    if (buy || isSell(order))
    {
        auto& quantities = buy ? secBuySell->second.buyByCompany : secBuySell->second.sellByCompany;
        if (const auto it = quantities.find(order.company()); it != end(quantities) && (it->second -= order.qty()) == 0)
        {
            quantities.erase(it);
        }
    }

    // cleanup empty
    if (secBuySell->second.buyByCompany.empty() && secBuySell->second.sellByCompany.empty())
    {
        m_secIdAggBuySell.erase(secBuySell);
    }
}
