#include "typing.hpp"
#include "turns.hpp"
#include <cassert>
int main(){
    using namespace codex;
    SetEnvironmentVariableW(L"CODEX_HOME",LR"(C:\Test Data\测试)");
    assert(findRoot()==LR"(C:\Test Data\测试)");
    SetEnvironmentVariableW(L"CODEX_HOME",nullptr);
    assert(findRoot()==envPath(L"USERPROFILE")+L"\\.codex");
    Reader reader;Sample sample;
    assert(!reader.poll(sample,L""));
    Ledger ledger;
    Turn a{"t1","1","inProgress",99}, b{"t2","2","inProgress",99};
    assert(ledger.update({a,b},100).active==2);
    a.status="completed";a.end=101;
    auto result=ledger.update({a,b},101);
    assert(result.done==1&&result.active==1);
    assert(ledger.update({a,b},102).done==0);
    b.status="failed";b.end=103;
    assert(ledger.update({a,b},103).failed==1);
    Turn c{"t3","3","interrupted",104,105};
    auto stop=ledger.update({c},105);
    assert(stop.stopped==1&&!stop.failed);
    puts("PASS custom and default roots, missing database, concurrent tasks and deduplication.");
}
