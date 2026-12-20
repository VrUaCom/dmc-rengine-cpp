#include <rengine/lsg/anatomical_field.hpp>
#include <fstream>
#include <iostream>
using namespace rengine::lsg;
int main(int argc,char**argv){
 if(argc!=2)return 2;
 std::ifstream in(argv[1],std::ios::binary);
 std::vector<char> bytes((std::istreambuf_iterator<char>(in)),{});
 DecodedGenome g;std::string err;
 if(!decode_genome(std::as_bytes(std::span(bytes)),g,err)){std::cerr<<err;return 3;}
 auto params=derive_character_parameters(g.value);
 AnatomicalPoint a;
 while(std::cin>>a.x>>a.y>>a.z){auto b=deform_anatomy_rest(a,params);std::cout<<b.x<<" "<<b.y<<" "<<b.z<<"\n";}
}
