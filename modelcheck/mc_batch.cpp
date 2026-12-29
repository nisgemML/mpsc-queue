// push_batch() publishes a whole chain with one exchange. Racing it with a
// single push, the batch must arrive complete, in order and uninterrupted.
#include "mpsc/queue.hpp"
#include <assert.h>
#include <pthread.h>

struct Node : mpsc::MpscNode { int value = 0; };

static mpsc::MpscQueue<Node> q;
static Node batch[3], single;
static int  got[4], received;

static void* batcher(void*) {
    Node* p[3];
    for (int i = 0; i < 3; ++i) { batch[i].value = i + 1; p[i] = &batch[i]; }
    q.push_batch(p, 3);
    return nullptr;
}
static void* pusher(void*) { single.value = 9; q.push(&single); return nullptr; }
static void take(Node* n) { assert(received < 4); got[received++] = n->value; }
static void* consumer(void*) {
    for (int i = 0; i < 4; ++i) if (Node* n = q.pop()) take(n);
    return nullptr;
}
int main() {
    pthread_t a, b, c;
    pthread_create(&a, nullptr, batcher, nullptr);
    pthread_create(&b, nullptr, pusher, nullptr);
    pthread_create(&c, nullptr, consumer, nullptr);
    pthread_join(a, nullptr); pthread_join(b, nullptr); pthread_join(c, nullptr);
    while (Node* n = q.pop()) take(n);
    assert(received == 4);
    const int s = (got[0] == 9) ? 1 : 0;
    assert(got[s] == 1 && got[s + 1] == 2 && got[s + 2] == 3);
    return 0;
}
