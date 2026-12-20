#pragma once

namespace trade {
enum class Action { none, buy, sell };

// One record per resource. Do not undo a completed lot at unchanged stock.
// A failed trade does not change stock and must remain retryable.
class Guard {
    int lastStock = -1, lastBuy = -1, lastSale = -1;
    Action last = Action::none;
public:
    Action decide(int stock, int buy, int sale) {
        if (buy != lastBuy || sale != lastSale || stock != lastStock) last = Action::none;
        lastBuy = buy;
        lastSale = sale;
        if (stock < 0 || buy < 0 || buy > sale || sale > 500) return Action::none;
        if (stock < buy && last != Action::sell) return Action::buy;
        if (stock > sale && last != Action::buy) return Action::sell;
        return Action::none;
    }
    void observe(Action request, int before, int after) {
        if ((request == Action::buy && after > before) ||
            (request == Action::sell && after < before)) {
            lastStock = after;
            last = request;
        }
    }
};
}
