// Shows that the queue is NOT linearizable, as queue.hpp says. This program
// asserts the property that does not hold: "if a push has completed, pop()
// does not report empty". The checker must find a counterexample: another
// producer is stopped between its exchange and its link.
#include "mpsc/queue.hpp"
#include <assert.h>
#include <atomic>
#include <pthread.h>

struct Node : mpsc::MpscNode { int value = 0; };

static mpsc::MpscQueue<Node> q;
static Node a, b;
static std::atomic<bool> b_done{false};

static void* slow(void*) { a.value = 1; q.push(&a); return nullptr; }
static void* fast(void*) {
    b.value = 2; q.push(&b);
    b_done.store(true, std::memory_order_release);
    return nullptr;
}
static void* consumer(void*) {
    if (b_done.load(std::memory_order_acquire)) assert(q.pop() != nullptr);
    return nullptr;
}
int main() {
    pthread_t x, y, z;
    pthread_create(&x, nullptr, slow, nullptr);
    pthread_create(&y, nullptr, fast, nullptr);
    pthread_create(&z, nullptr, consumer, nullptr);
    pthread_join(x, nullptr); pthread_join(y, nullptr); pthread_join(z, nullptr);
    return 0;
}
