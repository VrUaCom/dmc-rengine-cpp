#include <jni.h>
#include "rengine/lsg/fascia.hpp"
#include <vector>
#include <cstring>
// Packed bytes are little-endian 32-bit values on the supported arm64 ABI.
extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_vruacom_rengine_lsg_InspectorActivity_project(
 JNIEnv* env,jclass,jbyteArray values,jbyteArray spacing,jbyteArray faces,jfloat skin,jint level){
 if(!values||!spacing||!faces)return nullptr;
 const auto bytes=env->GetArrayLength(values), hb=env->GetArrayLength(spacing), tb=env->GetArrayLength(faces);
 if(hb<12||hb>65536||hb%4||bytes!=3*hb||tb<12||tb%12||tb>393216)return nullptr;
 std::vector<float> x(bytes/4+5), h(hb/4);
 std::vector<int> t(tb/4);
 env->GetByteArrayRegion(values,0,bytes,reinterpret_cast<jbyte*>(x.data()));
 env->GetByteArrayRegion(spacing,0,hb,reinterpret_cast<jbyte*>(h.data()));
 env->GetByteArrayRegion(faces,0,tb,reinterpret_cast<jbyte*>(t.data()));
 if(env->ExceptionCheck())return nullptr;
 rengine::lsg::FasciaStats stats{};
 if(!rengine::lsg::project_fascia(x.data(),h.data(),hb/4,t.data(),tb/12,skin,level,stats))return nullptr;
 static_assert(sizeof(stats)==20);
 std::memcpy(x.data()+bytes/4,&stats,20);
 auto result=env->NewByteArray(bytes+20);
 if(result)env->SetByteArrayRegion(result,0,bytes+20,reinterpret_cast<const jbyte*>(x.data()));
 return result;
}
