#include "GltfModel.h"
#include "AssetContract.h"
#include "WorldTypes.h"
#include "ThirdParty/json.hpp"
#include <fstream>
#include <iostream>
#include <cmath>
#include <stdexcept>
// Same pure camera conversion as DarkAgeWorld.cpp; avoid linking the world/game.
namespace Ashen { Vec2 ScreenToGround(Vec2 d) {
    return {CameraCos*d.x+CameraSin*d.y/CameraDepth,-CameraSin*d.x+CameraCos*d.y/CameraDepth};
} }
int main() {
    try {
        namespace fs=std::filesystem;
        const fs::path root=L"C:\\gamesogong\\GSE\\BaseProject_SE\\SimpleGame\\Assets\\Gemdoka";
        std::ifstream f(root/"asset_manifest.json");nlohmann::json catalog;f>>catalog;
        const auto rules=AssetContract::Read({root/"RUNTIME_CONTRACT.md"},catalog.dump(),30,12);
        unsigned assets=0,poses=0;
        std::shared_ptr<const GltfModel::Model> player;
        for (const char* group:{"npc_presets","animals","environment"}) for (const auto& a:catalog[group]) {
            std::string error;auto model=GltfModel::Load(root/a["file"].get<std::string>(),error);
            if(!model)throw std::runtime_error(a["id"].get<std::string>()+":"+error);
            if(a["id"]=="MG_Player_Modular")player=model;
            GltfModel::Projection projection;projection.preserveOrigin=true;projection.resolveDepth=!model->skins.empty();
            for(int i=-1;i<static_cast<int>(model->clips.size());++i) {
                GltfModel::Pose pose;pose.clip=i;pose.seconds=.35f;
                std::vector<MeshCache::Vertex> v;
                if(!GltfModel::Project(*model,pose,projection,v)||v.empty())throw std::runtime_error("empty projection");
                for(auto x:v)if(!std::isfinite(x.x)||!std::isfinite(x.y))throw std::runtime_error("nonfinite projection");
                ++poses;
            }
            ++assets;
        }
        if(!player)throw std::runtime_error("no modular player");
        const char* slots[]={"Head_","Chest_","Legs_","Hands_","Feet_"};
        for(unsigned code=0;code<1024;++code) for(unsigned weapon=0;weapon<4;++weapon) {
            std::vector<std::string> prefixes={"MG_Player_Modular__Base_","MG_Player_Modular__Weapon"+std::to_string(weapon)+"_"};
            for(unsigned i=0;i<5;++i)if((code>>(i*2))&3)prefixes.push_back("MG_Player_Modular__Tier"+std::to_string((code>>(i*2))&3)+"_"+slots[i]);
            GltfModel::Projection projection;projection.preserveOrigin=true;projection.resolveDepth=true;
            for(auto prefix:prefixes){bool hit=false;for(auto& p:player->primitives)if(p.meshName.compare(0,prefix.size(),prefix)==0){projection.meshSelection[p.meshName]=true;hit=true;}if(!hit)throw std::runtime_error("missing wardrobe prefix:"+prefix);}
            std::vector<MeshCache::Vertex> vertices;
            if(!GltfModel::Project(*player,{},projection,vertices))throw std::runtime_error("wardrobe projection failed");
        }
        // A small front decoration must remain visible over a large rear face,
        // even though its triangle centre sorts farther away. Also reverse input order.
        GltfModel::Model occlusion;occlusion.nodes.push_back({});occlusion.hierarchy={0};
        for(unsigned part=0;part<2;++part){
            GltfModel::Primitive p;p.doubleSided=true;p.node=0;p.color=part?std::array<float,4>{1,0,0,1}:std::array<float,4>{0,0,1,1};
            const float lo=part?4.f:0.f,hi=part?10.f:40.f,z=part?-1.f:0.f;
            for(auto point:{GltfModel::Vector{lo,lo,z},GltfModel::Vector{hi,lo,z},GltfModel::Vector{hi,hi,z},GltfModel::Vector{lo,hi,z}}){GltfModel::Vertex v;v.position=point;p.vertices.push_back(v);}
            p.indices={0,1,2,0,2,3};occlusion.primitives.push_back(p);
        }
        for(int order=0;order<2;++order){
            GltfModel::Projection p;p.preserveOrigin=true;p.resolveDepth=true;p.unitsPerMeter=1;
            std::vector<MeshCache::Vertex> v;if(!GltfModel::Project(occlusion,{},p,v))throw std::runtime_error("occlusion empty");
            bool red=false,blue=false;for(auto x:v){red=red||(x.r>0&&x.b==0);blue=blue||(x.b>0&&x.r==0);}
            if(!red||!blue)throw std::runtime_error("front decoration hidden by rear surface");
            std::swap(occlusion.primitives[0],occlusion.primitives[1]);
        }
        nlohmann::json report={{"passed",true},{"assets",assets},{"poses",poses},{"wardrobe_weapon_combinations",4096},{"depth_occlusion_regressions",2},{"game_executed",false}};
        std::ofstream("C:\\gamesogong\\work\\gemdoka_blender\\runtime_check.json")<<report.dump(2);
        std::cout<<report.dump()<<std::endl;return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<std::endl;return 1;}
}
