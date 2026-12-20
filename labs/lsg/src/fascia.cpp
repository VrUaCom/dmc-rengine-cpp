#include "rengine/lsg/fascia.hpp"
namespace rengine::lsg {
namespace {
float maxf(float a,float b){return a>b?a:b;}
float magnitude(float x){return x<0?-x:x;}
float residual(const float* x,const float* h,const int* tri,int n,float skin){
  float worst=0;
  for(int f=0;f<n;++f){
    int i=tri[f*3],j=tri[f*3+1],k=tri[f*3+2];
    for(int s=0;s<2;s++){
      float volume=0;
      for(int q=0;q<3;++q){
        int p=3*tri[f*3+q]+s;
        volume+=x[p+1]-x[p];
      }
      worst=maxf(worst,magnitude(volume)/(s?3*skin:h[i]+h[j]+h[k]));
    }
  }
  return worst;
}
}
bool project_fascia(float* x,const float* h,int count,const int* tri,int faces,
                    float skin,int level,FasciaStats& stats) noexcept {
  if(!x||!h||!tri||count<3||count>1000000||faces<1||faces>2000000||
      !(skin>.01f&&skin<100)||level<0||level>2)return false;
  for(int i=0;i<count;++i){
    if(!(h[i]>.01f&&h[i]<1000))return false;
    for(int j=0;j<3;j++)if(!(magnitude(x[3*i+j])<10000))return false;
  }
  for(int i=0;i<faces*3;i++)if(tri[i]<0||tri[i]>=count)return false;
  stats={0,0,1000,0,level==0?5:level==1?2:1};
  stats.worst_before=residual(x,h,tri,faces,skin);
  for(int pass=0;pass<stats.passes;pass++){
    // Constant-area triangular prisms: V=A/3*(t0+t1+t2).
    // Project the relative layer offsets along the reference normals.
    for(int f=0;f<faces;++f){
      const int* ids=tri+3*((pass&1)?faces-1-f:f);
      // Do not propagate corrections into cells ahead of the travelling front.
      bool reached=true;
      for(int q=0;q<3;q++){
        const int p=ids[q]*3;
        if(x[p]==0.f&&x[p+1]==0.f&&x[p+2]==0.f)reached=false;
      }
      if(!reached)continue;
      for(int layer=0;layer<2;layer++){
        float sum=0;
        for(int q=0;q<3;q++){
          int p=ids[q]*3+layer;
          sum+=x[p+1]-x[p];
        }
        float correction=sum*(layer?.78f:.48f)/6.f;
        for(int q=0;q<3;q++){
          int p=ids[q]*3+layer;
          x[p]+=correction;x[p+1]-=correction;
        }
      }
    }
    // Project ordered radial positions after every pass. Merging violating
    // adjacent blocks preserves the column centre even under large impulses.
    for(int i=0;i<count;i++){
      float* v=x+3*i;
      float a=v[0],b=v[1]+.75f*h[i],c=v[2]+.75f*(h[i]+skin);
      if(a<=b&&b<=c)continue;
      ++stats.contacts;
      float mean=(a+b+c)/3;
      if(a>b){a=b=(a+b)*.5f;if(b>c)a=b=c=mean;}
      else {b=c=(b+c)*.5f;if(a>b)a=b=c=mean;}
      v[0]=a;v[1]=b-.75f*h[i];v[2]=c-.75f*(skin+h[i]);
    }
  }
  stats.worst_after=residual(x,h,tri,faces,skin);
  for(int i=0;i<count;i++)for(int s=0;s<2;s++){
    float gap=(s?skin:h[i])+x[i*3+s+1]-x[i*3+s];
    if(gap<stats.min_gap)stats.min_gap=gap;
  }
  return true;
}
}
