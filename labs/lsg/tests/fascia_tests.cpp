#include "rengine/lsg/fascia.hpp"
#include <cstdio>
#include <cmath>
using namespace rengine::lsg;
int main(){
 int tri[]={0,1,2,2,1,3};
 for(int lod=0;lod<3;lod++){
   float h[]={2,5,4,10},x[]={4,-15,-24,0,-8,-14,5,0,-10,0,5,-12};
   FasciaStats m{};
   if(!project_fascia(x,h,4,tri,2,1.2f,lod,m))return 1;
   if(m.min_gap<.299f||!(m.worst_after<m.worst_before))return 2;
   for(float v:x){if(!std::isfinite(v))return 3;std::printf("%.9g ",v);}
   std::printf("%.9g %.9g %.9g\n",m.worst_before,m.worst_after,m.min_gap);
   int bad[]={-1,2,3};
   if(project_fascia(x,h,4,bad,1,1.f,lod,m))return 4;
 }
}
