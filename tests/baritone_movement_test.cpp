#include "../apollon-adapter/baritone/movement_input.h"
#include <cassert>
#include <cmath>
using eclient_baritone_input::toward;
static bool near(float a,float b){return std::abs(a-b)<.0001f;}
int main(){
    auto f=toward(0,1,0,false,1);assert(f.active && near(f.strafe,0) && near(f.forward,1) && !f.jump);
    auto r=toward(1,0,0,true,1);assert(near(r.strafe,1) && near(r.forward,0) && r.jump);
    auto y=toward(-1,0,90,false,.5f);assert(near(y.forward,.5f) && near(y.strafe,0));
    auto diagonal=toward(1,1,0,false,1);assert(near(std::hypot(diagonal.strafe,diagonal.forward),1));
    assert(!toward(0,0,0,false,1).active);
    assert(!toward(NAN,0,0,false,1).active);
}
