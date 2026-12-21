// SINH TỰ ĐỘNG bởi tools/gen_headers.js từ /data/*.json — KHÔNG SỬA TAY.
#pragma once
#include <stdint.h>
namespace lt {
constexpr const char* kDataHash = "8122e5c1";
constexpr int kSpeciesCount = 18;
constexpr int kSkillCount = 34;
constexpr int kItemCount = 14;
struct SpeciesDef { uint8_t id, line, stage, type, evolves_to, evolve_lvl; uint8_t base[6]; const char* name; };
struct SkillDef { uint8_t id, type, cat, power, acc, pp; int8_t prio; uint8_t crit; const char* name; };
struct LearnEntry { uint8_t lvl, skill; };
struct ItemDef { uint8_t id, kind; uint16_t price; int16_t hunger, happy, clean, health, energy; int8_t stat; uint8_t tp; const char* key; const char* name; };
constexpr SpeciesDef kSpecies[] = {
 {1,0,1,0,2,16,{42,46,36,63,38,59},"Embi"},
 {2,0,2,0,3,36,{59,66,51,89,54,84},"Flarix"},
 {3,0,3,0,0,0,{72,80,62,108,66,102},"Pyrofang"},
 {4,1,1,1,5,16,{52,41,44,55,52,41},"Splashu"},
 {5,1,2,1,6,36,{74,57,61,78,74,57},"Aquatter"},
 {6,1,3,1,0,0,{90,70,75,95,90,70},"Tidalord"},
 {7,2,1,2,8,16,{55,49,49,46,52,32},"Sproutie"},
 {8,2,2,2,9,36,{78,70,70,66,74,45},"Leafawn"},
 {9,2,3,2,0,0,{95,85,85,80,90,55},"Sylvarch"},
 {10,3,1,3,11,16,{38,55,41,55,38,58},"Voltik"},
 {11,3,2,3,12,36,{53,78,57,78,53,82},"Zapquill"},
 {12,3,3,3,0,0,{65,95,70,95,65,100},"Stormhedge"},
 {13,4,1,4,14,16,{58,58,70,26,38,35},"Pebbo"},
 {14,4,2,4,15,36,{82,82,98,37,53,49},"Rocklin"},
 {15,4,3,4,0,0,{100,100,120,45,65,60},"Terradon"},
 {16,5,1,5,17,16,{41,55,32,52,44,61},"Puffwing"},
 {17,5,2,5,18,36,{57,78,45,74,61,86},"Gustral"},
 {18,5,3,5,0,0,{70,95,55,90,75,105},"Zephyrion"},
};
constexpr SkillDef kSkills[] = {
 {1,6,0,40,100,35,0,0,"Húc"},
 {2,6,2,0,100,30,0,0,"Gầm Gừ"},
 {3,6,2,0,100,5,0,0,"Hồi Sức"},
 {4,6,2,0,100,20,0,0,"Tập Trung"},
 {5,0,0,40,100,25,0,0,"Cào Lửa"},
 {6,0,2,0,100,20,0,0,"Gầm Nhiệt"},
 {7,0,0,70,95,15,0,0,"Lao Hỏa"},
 {8,0,1,55,90,15,0,0,"Hồ Ly Hỏa"},
 {9,0,1,110,85,5,0,0,"Pyro Nova"},
 {10,1,1,40,100,25,0,0,"Tia Nước"},
 {11,1,2,0,100,20,0,0,"Màng Bọt"},
 {12,1,0,65,100,15,0,0,"Quật Sóng"},
 {13,1,1,80,100,10,0,0,"Triều Dâng"},
 {14,1,1,110,85,5,0,0,"Sóng Thần"},
 {15,2,0,40,100,25,0,0,"Roi Dây"},
 {16,2,2,0,75,10,0,0,"Phấn Ngủ"},
 {17,2,0,65,100,15,0,1,"Lưỡi Lá"},
 {18,2,1,50,100,15,0,0,"Hút Nhựa"},
 {19,2,0,100,90,5,0,0,"Đại Thụ Giáng"},
 {20,3,0,40,100,25,0,0,"Gai Tĩnh Điện"},
 {21,3,2,0,100,20,0,0,"Tích Điện"},
 {22,3,1,65,100,15,0,0,"Tia Sét"},
 {23,3,0,25,95,15,0,0,"Mưa Gai"},
 {24,3,1,110,80,5,0,0,"Lôi Trụ"},
 {25,4,0,45,95,25,0,0,"Ném Đá"},
 {26,4,2,0,100,20,0,0,"Cuộn Tròn"},
 {27,4,0,70,100,15,0,0,"Dậm Đất"},
 {28,4,2,0,100,15,0,0,"Mài Vảy"},
 {29,4,0,105,90,5,0,0,"Địa Chấn"},
 {30,5,0,40,100,25,0,0,"Mổ Gió"},
 {31,5,2,0,100,20,0,0,"Gió Thuận"},
 {32,5,1,60,100,15,0,1,"Cánh Gió"},
 {33,5,0,40,100,20,1,0,"Lao Nhanh"},
 {34,5,1,100,90,5,0,0,"Bão Táp"},
};
constexpr int kMaxLearn = 9;
constexpr LearnEntry kLearnset[6][kMaxLearn] = {
 {{1,1},{1,5},{5,6},{9,2},{14,7},{20,3},{24,8},{30,4},{36,9}},
 {{1,1},{1,10},{5,11},{9,2},{14,12},{20,3},{24,13},{30,4},{36,14}},
 {{1,1},{1,15},{5,16},{9,2},{14,17},{20,3},{24,18},{30,4},{36,19}},
 {{1,1},{1,20},{5,21},{9,2},{14,22},{20,3},{24,23},{30,4},{36,24}},
 {{1,1},{1,25},{5,26},{9,2},{14,27},{20,3},{24,28},{30,4},{36,29}},
 {{1,1},{1,30},{5,31},{9,2},{14,32},{20,3},{24,33},{30,4},{36,34}},
};
constexpr ItemDef kItems[] = {
 {1,0,5,150,10,0,0,0,-1,0,"berry","Quả Mọng"},
 {2,0,12,300,0,0,0,0,-1,0,"bread","Bánh Nướng"},
 {3,0,25,450,0,0,100,0,-1,0,"stew","Súp Linh Thảo"},
 {4,0,18,100,200,0,0,0,-1,0,"honey","Mật Linh"},
 {5,1,8,0,0,500,0,0,-1,0,"soap","Xà Phòng"},
 {6,1,15,0,250,0,0,0,-1,0,"toy_ball","Bóng Cầu Vồng"},
 {7,1,30,0,0,0,500,0,-1,0,"medicine","Thuốc Bổ"},
 {8,1,40,0,0,0,0,400,-1,0,"energy_drink","Nước Tăng Lực"},
 {9,2,120,0,0,0,0,0,0,4,"vit_hp","Viên Sinh Lực"},
 {10,2,120,0,0,0,0,0,1,4,"vit_atk","Viên Mãnh Lực"},
 {11,2,120,0,0,0,0,0,2,4,"vit_def","Viên Giáp Thạch"},
 {12,2,120,0,0,0,0,0,3,4,"vit_mag","Viên Linh Lực"},
 {13,2,120,0,0,0,0,0,4,4,"vit_res","Viên Kháng Ma"},
 {14,2,120,0,0,0,0,0,5,4,"vit_spd","Viên Tốc Phong"},
};
namespace bal {
constexpr int kLevelCap = 60;
constexpr int kStage2Lvl = 16;
constexpr int kStage3Lvl = 36;
constexpr int kNeedMax = 1000;
constexpr int kAwake_hunger = -40;
constexpr int kAsleep_hunger = -10;
constexpr int kAwake_happy = -25;
constexpr int kAsleep_happy = -5;
constexpr int kAwake_energy = -25;
constexpr int kAsleep_energy = 100;
constexpr int kAwake_clean = -20;
constexpr int kAsleep_clean = -5;
constexpr int kHealthLow = 150;
constexpr int kHealthLoss = 30;
constexpr int kHealthStarve = 80;
constexpr int kHealthRegenThr = 300;
constexpr int kHealthRegen = 15;
constexpr int kNightStart = 22;
constexpr int kNightEnd = 6;
constexpr int kNapStart = 13;
constexpr int kNapEnd = 14;
constexpr int kWakePenalty = 80;
constexpr int kUtcOffsetMin = 420;
constexpr int kMaxOfflineGapMin = 15;
constexpr int kForcedSleepMaxMin = 600;
constexpr int kTrainCooldownMin = 30;
constexpr int kTrainCostStat = 100;
constexpr int kTrainCostSkill = 80;
constexpr int kTrainMinHunger = 200;
constexpr int kTrainHappyCost = 40;
constexpr int kTpGain = 1;
constexpr int kMasteryGain = 5;
constexpr int kMasteryThr[3] = {20,60,150};
constexpr int kBondMax = 255;
constexpr int kBondPerAction = 1;
constexpr int kBondDailyCap = 10;
constexpr int kBondPerBattle = 2;
constexpr int kPlayHappy = 200;
constexpr int kHatchSeconds = 600;
constexpr int kWarmTapSeconds = 30;
constexpr int kWarmTapDailyCap = 10;
constexpr int kSessionsBase = 2;
constexpr double kSessionsPerLevel = 0.1667;
constexpr int kFeedXpPermille = 100;
constexpr int kSleepXpPermille = 150;
constexpr int kIvMax = 15;
constexpr int kTpPerStatCap = 100;
constexpr int kTpTotalCap = 200;
constexpr int kTpDivisor = 4;
constexpr int kStartCoins = 50;
constexpr int kNatureUp[7] = {-1,1,3,5,2,3,4};
constexpr int kNatureDown[7] = {-1,5,1,2,5,4,3};
}  // namespace bal
}  // namespace lt
