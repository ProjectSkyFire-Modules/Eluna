#ifndef ELUNA_SKYFIRE_QUERY_CALLBACKS_H
#define ELUNA_SKYFIRE_QUERY_CALLBACKS_H
#include "DatabaseEnv.h"
#include <functional>
#include <list>
class QueryCallbackProcessor
{
    struct Pending { QueryResultFuture future; std::function<void(QueryResult)> callback; };
    std::list<Pending> pending_;
public:
    void AddCallback(QueryResultFuture future, std::function<void(QueryResult)> callback)
    { pending_.push_back({std::move(future), std::move(callback)}); }
    void CancelAll() { pending_.clear(); }
    bool Empty() const { return pending_.empty(); }
    void ProcessReadyCallbacks()
    {
        // Detach ready callbacks before invoking Lua, which may enqueue more work.
        std::list<Pending> ready;
        for (auto it = pending_.begin(); it != pending_.end(); )
        {
            auto current = it++;
            if (current->future.ready()) ready.splice(ready.end(), pending_, current);
        }
        for (auto& work : ready) { QueryResult result; work.future.get(result); work.callback(result); }
    }
};
#endif
