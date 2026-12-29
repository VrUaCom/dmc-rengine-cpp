#include "rengine/lsg/fascia.hpp"
using namespace rengine::lsg;
namespace {
constexpr int N=16384,F=32768;
float x[3*N],thickness[N];int tri[3*F];FasciaStats stats;
}
extern "C" {
float* offsets(){return x;}
float* spacing(){return thickness;}
int* triangles(){return tri;}
float* report(){return &stats.worst_before;}
int solve(int n,int f,float skin,int lod){
 if(n>N||f>F)return 0;
 return project_fascia(x,thickness,n,tri,f,skin,lod,stats);
}
}
