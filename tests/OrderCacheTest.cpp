#include "OrderCache.h"

#include <algorithm>
#include <iostream>
#include <queue>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace
{

    int g_failures = 0;
    int g_checks = 0;

    void checkEq(const std::string& what, unsigned long long actual, unsigned long long expected)
    {
        ++g_checks;
        if (actual != expected)
        {
            ++g_failures;
            std::cerr << "FAIL: " << what << " expected=" << expected << " actual=" << actual << '\n';
        }
    }

    void checkTrue(const std::string& what, bool cond)
    {
        checkEq(what, cond ? 1 : 0, 1);
    }

    std::set<std::string> idsOf(const std::vector<Order>& orders)
    {
        std::set<std::string> ids;
        for (const auto& o : orders) ids.insert(o.orderId());
        return ids;
    }

    // Independent brute-force max-flow (Dinic) over individual orders.
    // Used only as a test oracle for the aggregated formula in OrderCache.
    struct Dinic
    {
        struct Edge { int to, rev; long long cap; };
        int n;
        std::vector<std::vector<Edge>> g;
        std::vector<int> level, it;
        explicit Dinic(int n) : n(n), g(n), level(n), it(n) {}
        void addEdge(int fr, int to, long long cap)
        {
            Edge a{to, (int)g[to].size(), cap};
            Edge b{fr, (int)g[fr].size(), 0};
            g[fr].push_back(a);
            g[to].push_back(b);
        }
        bool bfs(int s, int t)
        {
            std::fill(level.begin(), level.end(), -1);
            std::queue<int> q; level[s] = 0; q.push(s);
            while (!q.empty())
            {
                int v = q.front(); q.pop();
                for (auto& e : g[v]) if (e.cap > 0 && level[e.to] < 0) { level[e.to] = level[v] + 1; q.push(e.to); }
            }
            return level[t] >= 0;
        }
        long long dfs(int v, int t, long long f)
        {
            if (v == t) return f;
            for (int& i = it[v]; i < (int)g[v].size(); ++i)
            {
                Edge& e = g[v][i];
                if (e.cap > 0 && level[v] < level[e.to])
                {
                    long long d = dfs(e.to, t, std::min(f, e.cap));
                    if (d > 0) { e.cap -= d; g[e.to][e.rev].cap += d; return d; }
                }
            }
            return 0;
        }
        long long maxflow(int s, int t)
        {
            long long flow = 0, INF = (1LL << 60);
            while (bfs(s, t))
            {
                std::fill(it.begin(), it.end(), 0);
                long long f;
                while ((f = dfs(s, t, INF)) > 0) flow += f;
            }
            return flow;
        }
    };

    unsigned int bruteMatching(const std::vector<Order>& orders, const std::string& secId)
    {
        std::vector<Order> buys, sells;
        for (const auto& o : orders)
        {
            if (o.securityId() != secId) continue;
            if (o.side() == "Buy") buys.push_back(o);
            else if (o.side() == "Sell") sells.push_back(o);
        }
        int B = (int)buys.size(), S = (int)sells.size();
        int SRC = B + S, SNK = B + S + 1;
        Dinic dinic(B + S + 2);
        for (int i = 0; i < B; ++i) dinic.addEdge(SRC, i, buys[i].qty());
        for (int j = 0; j < S; ++j) dinic.addEdge(B + j, SNK, sells[j].qty());
        for (int i = 0; i < B; ++i)
            for (int j = 0; j < S; ++j)
                if (buys[i].company() != sells[j].company())
                    dinic.addEdge(i, B + j, (long long)4e12);
        return (unsigned int)dinic.maxflow(SRC, SNK);
    }

    void testReadMeMainExample()
    {
        OrderCache cache;
        cache.addOrder(Order("OrdId1", "SecId1", "Buy", 1000, "User1", "CompanyA"));
        cache.addOrder(Order("OrdId2", "SecId2", "Sell", 3000, "User2", "CompanyB"));
        cache.addOrder(Order("OrdId3", "SecId1", "Sell", 500, "User3", "CompanyA"));
        cache.addOrder(Order("OrdId4", "SecId2", "Buy", 600, "User4", "CompanyC"));
        cache.addOrder(Order("OrdId5", "SecId2", "Buy", 100, "User5", "CompanyB"));
        cache.addOrder(Order("OrdId6", "SecId3", "Buy", 1000, "User6", "CompanyD"));
        cache.addOrder(Order("OrdId7", "SecId2", "Buy", 2000, "User7", "CompanyE"));
        cache.addOrder(Order("OrdId8", "SecId2", "Sell", 5000, "User8", "CompanyE"));
        checkEq("readme SecId1", cache.getMatchingSizeForSecurity("SecId1"), 0);
        checkEq("readme SecId2", cache.getMatchingSizeForSecurity("SecId2"), 2700);
        checkEq("readme SecId3", cache.getMatchingSizeForSecurity("SecId3"), 0);
        checkEq("readme unknown sec", cache.getMatchingSizeForSecurity("Nope"), 0);
        checkEq("readme getAllOrders size", cache.getAllOrders().size(), 8);
    }

    void testReadMeMainExample0()
    {
        OrderCache cache;
        cache.addOrder(Order("OrdId1", "SecId1", "Sell", 3000, "User2", "CompanyB"));
        cache.addOrder(Order("OrdId2", "SecId1", "Buy",  1000, "User1", "CompanyB"));
        cache.addOrder(Order("OrdId3", "SecId1", "Sell", 500, "User3",  "CompanyA"));
        cache.addOrder(Order("OrdId4", "SecId1", "Buy",  600, "User4",  "CompanyA"));
        checkEq("readme SecId1", cache.getMatchingSizeForSecurity("SecId1"), 1100);
    }

    void testReadMeExample1()
    {
        OrderCache cache;
        cache.addOrder(Order("OrdId1", "SecId1", "Sell", 100, "User10", "Company2"));
        cache.addOrder(Order("OrdId2", "SecId3", "Sell", 200, "User8", "Company2"));
        cache.addOrder(Order("OrdId3", "SecId1", "Buy", 300, "User13", "Company2"));
        cache.addOrder(Order("OrdId4", "SecId2", "Sell", 400, "User12", "Company2"));
        cache.addOrder(Order("OrdId5", "SecId3", "Sell", 500, "User7", "Company2"));
        cache.addOrder(Order("OrdId6", "SecId3", "Buy", 600, "User3", "Company1"));
        cache.addOrder(Order("OrdId7", "SecId1", "Sell", 700, "User10", "Company2"));
        cache.addOrder(Order("OrdId8", "SecId1", "Sell", 800, "User2", "Company1"));
        cache.addOrder(Order("OrdId9", "SecId2", "Buy", 900, "User6", "Company2"));
        cache.addOrder(Order("OrdId10", "SecId2", "Sell", 1000, "User5", "Company1"));
        cache.addOrder(Order("OrdId11", "SecId1", "Sell", 1100, "User13", "Company2"));
        cache.addOrder(Order("OrdId12", "SecId2", "Buy", 1200, "User9", "Company2"));
        cache.addOrder(Order("OrdId13", "SecId1", "Sell", 1300, "User1", "Company2"));
        checkEq("ex1 SecId1", cache.getMatchingSizeForSecurity("SecId1"), 300);
        checkEq("ex1 SecId2", cache.getMatchingSizeForSecurity("SecId2"), 1000);
        checkEq("ex1 SecId3", cache.getMatchingSizeForSecurity("SecId3"), 600);
    }

    void testReadMeExample2()
    {
        OrderCache cache;
        cache.addOrder(Order("OrdId1", "SecId3", "Sell", 100, "User1", "Company1"));
        cache.addOrder(Order("OrdId2", "SecId3", "Sell", 200, "User3", "Company2"));
        cache.addOrder(Order("OrdId3", "SecId1", "Buy", 300, "User2", "Company1"));
        cache.addOrder(Order("OrdId4", "SecId3", "Sell", 400, "User5", "Company2"));
        cache.addOrder(Order("OrdId5", "SecId2", "Sell", 500, "User2", "Company1"));
        cache.addOrder(Order("OrdId6", "SecId2", "Buy", 600, "User3", "Company2"));
        cache.addOrder(Order("OrdId7", "SecId2", "Sell", 700, "User1", "Company1"));
        cache.addOrder(Order("OrdId8", "SecId1", "Sell", 800, "User2", "Company1"));
        cache.addOrder(Order("OrdId9", "SecId1", "Buy", 900, "User5", "Company2"));
        cache.addOrder(Order("OrdId10", "SecId1", "Sell", 1000, "User1", "Company1"));
        cache.addOrder(Order("OrdId11", "SecId2", "Sell", 1100, "User6", "Company2"));
        checkEq("ex2 SecId1", cache.getMatchingSizeForSecurity("SecId1"), 900);
        checkEq("ex2 SecId2", cache.getMatchingSizeForSecurity("SecId2"), 600);
        checkEq("ex2 SecId3", cache.getMatchingSizeForSecurity("SecId3"), 0);
    }

    void testCancelOrder()
    {
        OrderCache cache;
        cache.addOrder(Order("O1", "S1", "Buy", 100, "U1", "C1"));
        cache.addOrder(Order("O2", "S1", "Sell", 100, "U2", "C2"));
        checkEq("before cancel match", cache.getMatchingSizeForSecurity("S1"), 100);
        cache.cancelOrder("O1");
        checkEq("after cancel match", cache.getMatchingSizeForSecurity("S1"), 0);
        checkEq("after cancel size", cache.getAllOrders().size(), 1);
        checkTrue("remaining is O2", idsOf(cache.getAllOrders()) == std::set<std::string>{"O2"});
        cache.cancelOrder("does-not-exist");  // no-op, must not crash
        checkEq("cancel unknown no-op", cache.getAllOrders().size(), 1);
        cache.cancelOrder("O2");
        checkEq("empty after cancels", cache.getAllOrders().size(), 0);
    }

    void testCancelOrdersForUser()
    {
        OrderCache cache;
        cache.addOrder(Order("O1", "S1", "Buy", 100, "U1", "C1"));
        cache.addOrder(Order("O2", "S1", "Sell", 100, "U1", "C2"));
        cache.addOrder(Order("O3", "S2", "Buy", 50, "U2", "C1"));
        cache.cancelOrdersForUser("U1");
        checkTrue("user cancel leaves O3", idsOf(cache.getAllOrders()) == std::set<std::string>{"O3"});
        cache.cancelOrdersForUser("nobody");
        checkEq("unknown user no-op", cache.getAllOrders().size(), 1);
    }

    void testCancelForSecIdWithMinimumQty()
    {
        OrderCache cache;
        cache.addOrder(Order("O1", "S1", "Buy", 100, "U1", "C1"));
        cache.addOrder(Order("O2", "S1", "Sell", 200, "U2", "C2"));
        cache.addOrder(Order("O3", "S1", "Sell", 300, "U3", "C2"));
        cache.addOrder(Order("O4", "S2", "Buy", 999, "U4", "C1"));
        cache.cancelOrdersForSecIdWithMinimumQty("S1", 200);  // qty >= minQty: O2,O3
        checkTrue("minQty keeps O1,O4", idsOf(cache.getAllOrders()) == (std::set<std::string>{"O1", "O4"}));
        // Boundary: qty == minQty is removed.
        cache.cancelOrdersForSecIdWithMinimumQty("S1", 100);
        checkTrue("minQty boundary", idsOf(cache.getAllOrders()) == std::set<std::string>{"O4"});
        // minQty 0 removes everything for that security.
        cache.cancelOrdersForSecIdWithMinimumQty("S2", 0);
        checkEq("minQty 0 clears sec", cache.getAllOrders().size(), 0);
        cache.cancelOrdersForSecIdWithMinimumQty("Nope", 0);
        checkEq("unknown sec no-op", cache.getAllOrders().size(), 0);
    }

    void testCancelForSecIdWithMinimumQtyManyOrders()
    {
        // Regression: cancelling while iterating the per-security id set
        // invalidated the iterator and crashed/corrupted the cache.
        OrderCache cache;
        for (int i = 0; i < 200; ++i)
        {
            cache.addOrder(Order("O" + std::to_string(i), "S1", (i % 2 ? "Buy" : "Sell"), 10,
                                 "U" + std::to_string(i % 5), "C" + std::to_string(i % 3)));
        }
        cache.addOrder(Order("Keep", "S2", "Buy", 10, "U1", "C1"));
        cache.cancelOrdersForSecIdWithMinimumQty("S1", 0);
        checkEq("minQty many: only S2 order remains", cache.getAllOrders().size(), 1);
        checkTrue("minQty many: remaining is Keep", idsOf(cache.getAllOrders()) == std::set<std::string>{"Keep"});
        checkEq("minQty many: no matching left", cache.getMatchingSizeForSecurity("S1"), 0);
    }

    void testMatchingEdgeCases()
    {
        {  // Quantity cannot be reused across matches.
            OrderCache c;
            c.addOrder(Order("B1", "ABCD", "Buy", 10000, "U1", "CA"));
            c.addOrder(Order("S1", "ABCD", "Sell", 2000, "U2", "CB"));
            c.addOrder(Order("S2", "ABCD", "Sell", 1000, "U3", "CC"));
            checkEq("buy vs many sells", c.getMatchingSizeForSecurity("ABCD"), 3000);
        }
        {  // Dominant company limits matching.
            OrderCache c;
            c.addOrder(Order("B1", "S", "Buy", 1000, "U1", "C1"));
            c.addOrder(Order("S1", "S", "Sell", 1000, "U2", "C1"));
            c.addOrder(Order("S2", "S", "Sell", 10, "U3", "C2"));
            checkEq("dominant company", c.getMatchingSizeForSecurity("S"), 10);
        }
        {  // Empty / single side / zero qty.
            OrderCache c;
            checkEq("empty cache", c.getMatchingSizeForSecurity("S"), 0);
            c.addOrder(Order("B1", "S", "Buy", 0, "U1", "C1"));
            c.addOrder(Order("S1", "S", "Sell", 100, "U2", "C2"));
            checkEq("zero qty buy", c.getMatchingSizeForSecurity("S"), 0);
        }
        {  // Duplicate orderId throws and leaves the cache unchanged.
            OrderCache c;
            c.addOrder(Order("O1", "S", "Buy", 100, "U1", "C1"));
            bool threwInvalidArgument = false;
            try
            {
                c.addOrder(Order("O1", "S", "Sell", 100, "U1", "C1"));
            }
            catch (const std::invalid_argument&)
            {
                threwInvalidArgument = true;
            }
            checkTrue("duplicate add throws invalid_argument", threwInvalidArgument);
            checkEq("duplicate add leaves size unchanged", c.getAllOrders().size(), 1);
            c.addOrder(Order("O2", "S", "Sell", 40, "U2", "C2"));
            checkEq("duplicate add leaves original order unchanged", c.getMatchingSizeForSecurity("S"), 40);
            // The id becomes available again after cancellation.
            c.cancelOrder("O1");
            c.addOrder(Order("O1", "S", "Buy", 100, "U1", "C1"));
            checkEq("re-add after cancel does not throw", c.getAllOrders().size(), 2);
        }
    }

    void testRandomizedAgainstBruteForce()
    {
        std::mt19937 rng(12345);
        const std::vector<std::string> secs = {"S1", "S2", "S3"};
        const std::vector<std::string> companies = {"C1", "C2", "C3", "C4"};
        for (int trial = 0; trial < 300; ++trial)
        {
            OrderCache cache;
            int n = 1 + (int)(rng() % 14);
            for (int i = 0; i < n; ++i)
            {
                cache.addOrder(Order("O" + std::to_string(i), secs[rng() % secs.size()],
                                     (rng() % 2 ? "Buy" : "Sell"), (unsigned)(rng() % 21),
                                     "U" + std::to_string(rng() % 5), companies[rng() % companies.size()]));
            }
            // Random cancellations, then compare again.
            if (trial % 3 == 0)
            {
                cache.cancelOrder("O0");
                cache.cancelOrdersForUser("U1");
                cache.cancelOrdersForSecIdWithMinimumQty("S1", 10);
            }
            auto all = cache.getAllOrders();
            for (const auto& sec : secs)
            {
                checkEq("random trial " + std::to_string(trial) + " " + sec,
                        cache.getMatchingSizeForSecurity(sec), bruteMatching(all, sec));
            }
        }
    }

    void testBatchAdd()
    {
        OrderCache cache;
        for (int i = 0; i < 100; ++i)
        {
            cache.addOrder(Order("SB" + std::to_string(i), "S", "Buy", 5, "U1", "C1"));
            cache.addOrder(Order("SS" + std::to_string(i), "S", "Sell", 5, "U2", "C2"));
        }
        checkEq("batch size", cache.getAllOrders().size(), 200);
        checkEq("batch matching", cache.getMatchingSizeForSecurity("S"), 500);
    }

    void testRepeatedConstruction()
    {
        for (int i = 0; i < 50; ++i)
        {
            OrderCache cache;
            cache.addOrder(Order("L1", "S", "Buy", 10, "U1", "C1"));
            cache.addOrder(Order("L2", "S", "Sell", 10, "U2", "C2"));
            checkEq("lifecycle matching", cache.getMatchingSizeForSecurity("S"), 10);
        }
        checkTrue("lifecycle loop completed", true);
    }

}  // namespace

int main()
{
    testReadMeMainExample();
    testReadMeMainExample0();
    testReadMeExample1();
    testReadMeExample2();
    testCancelOrder();
    testCancelOrdersForUser();
    testCancelForSecIdWithMinimumQty();
    testCancelForSecIdWithMinimumQtyManyOrders();
    testMatchingEdgeCases();
    testRandomizedAgainstBruteForce();
    testBatchAdd();
    testRepeatedConstruction();
    std::cout << (g_failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED") << " (" << g_checks
        << " checks, " << g_failures << " failures)\n";
    return g_failures == 0 ? 0 : 1;
}
