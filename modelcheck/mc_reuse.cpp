// The node reuse rule (see pop() in queue.hpp): a popped node may be pushed
// again only after a LATER pop() has returned a different node.
//
// Build with -DTOO_EARLY to break the rule by reusing a node as soon as it is
// popped. The checker must then find a failure. -DSHOW_REUSE must also fail: it
// proves the passing run does include executions where the node is reused.
#include "mpsc/queue.hpp"
#include <assert.h>
#include <atomic>
#include <pthread.h>

struct Node : mpsc::MpscNode { int value = 0; };

static mpsc::MpscQueue<Node> q;
static Node a, b, other;
static std::atomic<bool> a_free{false};
static int  received, sum;
static Node* held;

static void pop_once() {
    Node* n = q.pop();
    if (!n) return;
    ++received;
    sum += n->value;
    assert(received <= 4);                         // a self-linked node repeats forever
#ifdef TOO_EARLY
    if (n == &a) a_free.store(true, std::memory_order_release);
#else
    if (held == &a) a_free.store(true, std::memory_order_release);
#endif
    held = n;
}
static void* producer(void*) {
    a.value = 1;  q.push(&a);
    b.value = 10; q.push(&b);
    if (a_free.load(std::memory_order_acquire)) {  // reuse only if released
        a_free.store(false, std::memory_order_relaxed);
        a.value = 100;
        q.push(&a);
        return &a;
    }
    return nullptr;
}
static void* producer2(void*) { other.value = 1000; q.push(&other); return nullptr; }
static void* consumer(void*) { for (int i = 0; i < 3; ++i) pop_once(); return nullptr; }

int main() {
    pthread_t p, p2, c;
    void* reused;
    pthread_create(&p, nullptr, producer, nullptr);
    pthread_create(&p2, nullptr, producer2, nullptr);
    pthread_create(&c, nullptr, consumer, nullptr);
    pthread_join(p, &reused); pthread_join(p2, nullptr); pthread_join(c, nullptr);
    for (int i = 0; i < 5; ++i) pop_once();
#ifdef SHOW_REUSE
    assert(!reused);                               // must fail: reuse really happens
#endif
    assert(received == (reused ? 4 : 3));
    assert(sum == (reused ? 1111 : 1011));
    return 0;
}
