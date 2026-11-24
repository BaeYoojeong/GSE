#include "GltfModel.h"
#include "Facing.h"
#include "ThirdParty/json.hpp"
#include <fstream>
#include <iostream>
namespace Ashen { Vec2 ScreenToGround(Vec2 d) {return {CameraCos*d.x+CameraSin*d.y/CameraDepth,-CameraSin*d.x+CameraCos*d.y/CameraDepth};} }
int main(int argc,char**argv){
 std::string error;auto model=GltfModel::Load(L"C:\\gamesogong\\GSE\\BaseProject_SE\\SimpleGame\\Assets\\Gemdoka\\GLB\\MG_Player_Modular.glb",error);
 if(!model){std::cerr<<error;return 1;}
 nlohmann::json all=nlohmann::json::array();
 const bool madoka=argc>2&&std::string(argv[2])=="madoka";
 for(auto clip:{"Idle","Walk","Cast"})for(int d=0;d<8;d++){
  GltfModel::Projection p;p.preserveOrigin=true;p.resolveDepth=true;p.yawRadians=Ashen::Facing::Yaw(d)+3.141592654f;
  for(auto& prim:model->primitives){
   const auto& name=prim.meshName;
   const bool base=madoka?(name.find("__Base_Body_")!=std::string::npos||name.find("__Base_Face_")!=std::string::npos):name.find("__Base_")!=std::string::npos;
   if(base||name.find(madoka?"__Madoka_":"__Tier3_")!=std::string::npos||name.find("__Weapon0_")!=std::string::npos)p.meshSelection[name]=true;
  }
  GltfModel::Pose pose;pose.clip=GltfModel::FindClip(*model,clip);pose.seconds=std::string(clip)=="Cast"?.2f:.25f;
  std::vector<MeshCache::Vertex>v;if(!GltfModel::Project(*model,pose,p,v))return 2;
  nlohmann::json points=nlohmann::json::array();for(auto&x:v)points.push_back({x.x,x.y,x.r,x.g,x.b,x.a});
  all.push_back({{"clip",clip},{"direction",d},{"vertices",points}});
 }
 std::ofstream(argc>1?argv[1]:"work/gemdoka_blender/character_before.json")<<all.dump();
}
