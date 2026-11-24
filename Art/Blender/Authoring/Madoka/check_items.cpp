#include "Inventory.h"
#include "GltfModel.h"
#include "WorldTypes.h"
#include "Facing.h"
#include "ThirdParty/json.hpp"
#include <sstream>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
namespace Ashen { Vec2 ScreenToGround(Vec2 d){return {CameraCos*d.x+CameraSin*d.y/CameraDepth,-CameraSin*d.x+CameraCos*d.y/CameraDepth};} }
using namespace Ashen;
void require(bool v,const char*m){if(!v)throw std::runtime_error(m);}
int main(){try{
 static_assert(static_cast<unsigned>(ItemId::StarterBoots)==22);
 static_assert(static_cast<unsigned>(ItemId::MadokaHeadpiece)==23);
 static_assert(ItemTypeCount==28);
 Inventory fresh;
 const wchar_t* names[]={L"마도카의 머리장식",L"마도카의 상의",L"마도카의 하의",L"마도카의 장갑",L"마도카의 신발"};
 for(unsigned i=0;i<5;i++){
  require(fresh.Quantity(StarterOutfit[i])==1,"old starter removed");require(fresh.Quantity(MadokaOutfit[i])==1,"new costume missing");
  require(fresh.Equipped(static_cast<ArmorSlot>(i))==MadokaOutfit[i],"new costume not equipped");
  require(std::wstring(FindItem(MadokaOutfit[i])->name)==names[i],"wrong item name");
 }
 // Real pre-extension V4 record: old equipment and cosmetic ownership must survive.
 std::ostringstream old;old<<"INVENTORY_V4 1 23";
 for(unsigned i=0;i<23;i++)old<<' '<<(i==3?7:(i==0||i==1||i==6||i==12||i>=18?1:0));
 const auto empty=(std::numeric_limits<unsigned>::max)();
 old<<" 6 12 20 21 22 6 "<<empty<<' '<<empty<<' '<<empty<<' '<<empty;
 Inventory migrated;std::istringstream previous(old.str());require(migrated.Read(previous),"legacy migration rejected");
 require(migrated.Quantity(ItemId::IronChest)==1&&migrated.Quantity(ItemId::ClothHelmet)==1&&migrated.Quantity(ItemId::HealingPotion)==7,"old item quantities changed");
 require(migrated.Equipped()==ItemId::IronStaff,"old weapon changed");
 for(unsigned i=0;i<5;i++)require(migrated.Equipped(static_cast<ArmorSlot>(i))==MadokaOutfit[i]&&migrated.Appearance(static_cast<ArmorSlot>(i))==ItemId::Count,"migration did not visibly equip new set");
 require(migrated.Unequip(ArmorSlot::Chest)&&migrated.EquipAppearance(ItemId::ClothHelmet),"mixed equipment setup failed");
 std::ostringstream saved;migrated.Write(saved);Inventory loaded;std::istringstream current(saved.str());require(loaded.Read(current),"new record rejected");
 require(loaded.Equipped(ArmorSlot::Chest)==ItemId::Count&&loaded.Appearance(ArmorSlot::Head)==ItemId::ClothHelmet,"reload forced costume back on");
 require(loaded.Quantity(ItemId::MadokaTop)==1&&loaded.Quantity(ItemId::StarterDress)==1&&loaded.Quantity(ItemId::IronChest)==1,"mixed inventory lost items");
 const auto original=loaded.VisualArmorCode();std::istringstream bad("INVENTORY_V4 0 28 1");require(!loaded.Read(bad)&&loaded.VisualArmorCode()==original,"partial record mutated inventory");
 std::string error;auto model=GltfModel::Load(L"C:\\gamesogong\\GSE\\BaseProject_SE\\SimpleGame\\Assets\\Gemdoka\\GLB\\MG_Player_Modular.glb",error);require(!!model,error.c_str());
 const char* slots[]={"Head_","Chest_","Legs_","Hands_","Feet_"};unsigned combinations=0,maxVertices=0;
 for(unsigned combination=0;combination<3125;++combination)for(unsigned weapon=0;weapon<4;++weapon){
  unsigned code=combination;std::array<unsigned,5> state;for(auto&x:state){x=code%5;code/=5;}
  std::vector<std::string> prefixes={"MG_Player_Modular__Base_Body_","MG_Player_Modular__Base_Face_",state[0]==4?"MG_Player_Modular__Madoka_Hair_":"MG_Player_Modular__Base_Hair_","MG_Player_Modular__Weapon"+std::to_string(weapon)+"_"};
  for(unsigned i=0;i<5;i++)if(state[i])prefixes.push_back(std::string("MG_Player_Modular__")+(state[i]==4?"Madoka_":"Tier"+std::to_string(state[i])+"_")+slots[i]);
  GltfModel::Projection projection;projection.preserveOrigin=true;projection.resolveDepth=true;projection.yawRadians=Facing::Yaw(3)+3.141592654f;
  for(auto&prefix:prefixes){bool found=false;for(auto&p:model->primitives)if(p.meshName.compare(0,prefix.size(),prefix)==0){projection.meshSelection[p.meshName]=true;found=true;}require(found,("missing slot:"+prefix).c_str());}
  std::vector<MeshCache::Vertex> v;require(GltfModel::Project(*model,{},projection,v),"mixed costume projection failed");maxVertices=(std::max)(maxVertices,static_cast<unsigned>(v.size()));++combinations;
 }
 nlohmann::json report={{"passed",true},{"old_item_ids_preserved",true},{"old_quantities_preserved",true},{"one_time_grant_and_equip",true},{"reload_keeps_unequipped_slots",true},{"mixed_outfit_weapon_combinations",combinations},{"maximum_pose_vertices",maxVertices},{"real_save_modified",false}};
 std::ofstream("C:\\gamesogong\\outputs\\Madoka_Outfit\\verification.json")<<report.dump(2);std::cout<<report.dump()<<std::endl;
 }catch(const std::exception&e){std::cerr<<e.what()<<std::endl;return 1;}}
