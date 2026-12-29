// Producers push while the consumer pops. In every possible execution:
// each node arrives exactly once, and each producer's nodes arrive in order.
// `value` is a plain int on purpose, so the checker also reports a data race
// if a push does not publish the node's contents to the consumer.
#include "mpsc/queue.hpp"
#include <assert.h>
#include <pthread.h>

#ifndef PER_PRODUCER
#define PER_PRODUCER 2
#endif
#ifndef PRODUCERS
#define PRODUCERS 2
#endif
constexpr int kProducers = PRODUCERS;   // 2 or 3

struct Node : mpsc::MpscNode { int value = 0; };

static mpsc::MpscQueue<Node> q;
static Node nodes[kProducers][PER_PRODUCER];
static int  next_expected[kProducers];   // consumer only, then main after join
static int  received;

static void take(Node* n) {
    const int producer = n->value / 100, seq = n->value % 100 - 1;
    assert(producer >= 0 && producer < kProducers);
    assert(seq == next_expected[producer]);        // in order, not repeated
    ++next_expected[producer];
    ++received;
}
template <int P> static void* producer(void*) {
    for (int i = 0; i < PER_PRODUCER; ++i) {
        nodes[P][i].value = P * 100 + i + 1;
        q.push(&nodes[P][i]);
    }
    return nullptr;
}
static void* consumer(void*) {
    for (int i = 0; i < kProducers * PER_PRODUCER; ++i)
        if (Node* n = q.pop()) take(n);            // nullptr is allowed here
    return nullptr;
}
int main() {
    pthread_t a, b, c;
#if PRODUCERS == 3
    pthread_t d;
    pthread_create(&d, nullptr, producer<2>, nullptr);
#endif
    pthread_create(&a, nullptr, producer<0>, nullptr);
    pthread_create(&b, nullptr, producer<1>, nullptr);
    pthread_create(&c, nullptr, consumer, nullptr);
    pthread_join(a, nullptr); pthread_join(b, nullptr); pthread_join(c, nullptr);
#if PRODUCERS == 3
    pthread_join(d, nullptr);
#endif
    // All pushes have completed, so nothing may still be hidden.
    while (Node* n = q.pop()) take(n);
    assert(received == kProducers * PER_PRODUCER);
    return 0;
}
