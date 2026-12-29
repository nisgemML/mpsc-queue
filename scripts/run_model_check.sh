#!/usr/bin/env bash
# Model-checks include/mpsc/queue.hpp with GenMC, which explores every
# execution the C++ memory model allows for a small program.
# See modelcheck/README.md for what this does and does not show.
#
# Usage: scripts/run_model_check.sh [path/to/genmc]
#
# Part 1 must pass. Parts 2 and 3 must FAIL: they break a rule or weaken one
# memory ordering at a time, which shows the checks can find mistakes.
set -u
cd "$(dirname "$0")/.."
GENMC="${1:-genmc}"
command -v "$GENMC" >/dev/null || { echo "genmc not found: $GENMC (see modelcheck/README.md)" >&2; exit 2; }
"$GENMC" --version 2>&1 | grep -iE "v?[0-9]+\.[0-9]+" | head -2
TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
bad=0

# check <pass|fail> <label> <model> <include dir> <program> [flags...]
check() {
    local want=$1 label=$2 model=$3 inc=$4 prog=$5; shift 5
    "$GENMC" "--$model" --disable-estimation -- -std=c++20 "-I$inc" "$@" "modelcheck/$prog" >"$TMP/out" 2>&1
    local got=error
    grep -q "No errors were detected" "$TMP/out" && got=pass
    grep -qE "Error: (Safety violation|Non-atomic race)" "$TMP/out" && got=fail
    local n; n=$(sed -n 's/.*complete executions explored: //p' "$TMP/out")
    local why; why=$(sed -n 's/^Error: //p' "$TMP/out" | head -1)
    if [ "$got" = "$want" ]; then printf 'ok    '; else printf 'WRONG '; bad=1; fi
    printf '%-46s %-5s %-5s %s\n' "$label" "$model" "$got" "${why:-$n executions}"
    [ "$got" != error ] || cat "$TMP/out"
}

# weaken <label> <program> <exact text in queue.hpp> <replacement>
weaken() {
    rm -rf "$TMP/inc"; cp -r include "$TMP/inc"
    python3 - "$TMP/inc/mpsc/queue.hpp" "$3" "$4" <<'PY' || { bad=1; return; }
import sys
path, old, new = sys.argv[1:]
s = open(path).read()
if s.count(old) != 1: sys.exit(f"WRONG expected exactly one match in queue.hpp for: {old}")
open(path, "w").write(s.replace(old, new))
PY
    check fail "$1" rc11 "$TMP/inc" "$2"
}

echo "== 1. The queue as written: must pass"
for model in rc11 imm; do
    check pass "delivery, 2 producers x 2"        $model include mc_delivery.cpp
    check pass "delivery, 2 producers x 3"        $model include mc_delivery.cpp -DPER_PRODUCER=3
    check pass "delivery, 3 producers x 1"        $model include mc_delivery.cpp -DPRODUCERS=3 -DPER_PRODUCER=1
    check pass "push_batch racing a push"         $model include mc_batch.cpp
    check pass "node reuse, following the rule"   $model include mc_reuse.cpp
done
echo "== 2. Things queue.hpp says are not allowed or not true: must fail"
check fail "node reused too early"                rc11 include mc_reuse.cpp -DTOO_EARLY
check fail "reuse does happen in the passing run" rc11 include mc_reuse.cpp -DSHOW_REUSE
check fail "claim: a completed push is visible"   rc11 include mc_hidden_push.cpp
echo "== 3. Each memory ordering weakened in turn: must fail"
P2='tail_.exchange(node, std::memory_order_acq_rel); // Step 2'
B3='tail_.exchange(last, std::memory_order_acq_rel);  // B3'
weaken "push exchange without acquire" mc_delivery.cpp "$P2" 'tail_.exchange(node, std::memory_order_release);'
weaken "push exchange without release" mc_delivery.cpp "$P2" 'tail_.exchange(node, std::memory_order_acquire);'
weaken "push link relaxed"             mc_delivery.cpp 'prev->next.store(node, std::memory_order_release);' 'prev->next.store(node, std::memory_order_relaxed);'
weaken "pop load relaxed"              mc_delivery.cpp 'next = head->next.load(std::memory_order_acquire); // (1)' 'next = head->next.load(std::memory_order_relaxed);'
weaken "batch exchange without acquire" mc_batch.cpp "$B3" 'tail_.exchange(last, std::memory_order_release);'
weaken "batch exchange without release" mc_batch.cpp "$B3" 'tail_.exchange(last, std::memory_order_acquire);'
weaken "batch link relaxed"            mc_batch.cpp 'prev->next.store(first, std::memory_order_release);' 'prev->next.store(first, std::memory_order_relaxed);'
echo
[ $bad -eq 0 ] && echo "ALL AS EXPECTED" || echo "SOMETHING IS WRONG (see lines marked WRONG)"
exit $bad
