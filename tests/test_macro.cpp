#include "../native/macro.hpp"
#include "../native/timing.hpp"
#include <cassert>
#include <iostream>
using namespace automator;
int main(){
    Macro m{{100,'M',-50,60},{0,'D',1,0},{1000,'U',1,0},{500,'K',65,0},{500,'R',65,0}};
    std::stringstream s;write(s,m);auto a=read(s);
    assert(a.size()==m.size()&&a[0].a==-50&&a[4].type=='R');
    assert(scaled_delay(1000,2)==500);assert(scaled_delay(1000,0.5)==2000);
    for(auto bad:{"WRONG\n","AUTOMATOR 2\n-1 M 0 0\n","AUTOMATOR 2\n0 D 9 0\n","AUTOMATOR 2\n0 K 121 0\n","AUTOMATOR 2\n0 M 0 0 trailing\n"}){
        bool thrown=false;try{std::stringstream b(bad);read(b);}catch(const std::exception&){thrown=true;}assert(thrown);
    }
    Macro longMacro(25,{max_delay,'M',0,0});
    bool thrown=false;try{validate(longMacro);}catch(...){thrown=true;}assert(thrown);
    assert(repeat_pending(0,0)&&repeat_pending(99999999,0));
    assert(repeat_pending(0,1)&&!repeat_pending(1,1)&&!repeat_pending(0,-1));
    using C=std::chrono::steady_clock;using namespace std::chrono;
    auto t=C::time_point{};
    assert(next_click(t,t+milliseconds(2),milliseconds(10))==t+milliseconds(10));
    assert(next_click(t,t+milliseconds(50),milliseconds(10))==t+milliseconds(60));
    std::cout<<"Native-format and scheduling tests passed\n";
}
