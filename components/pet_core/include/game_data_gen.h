// SINH TỰ ĐỘNG bởi tools/gen_headers.js từ /data/*.json — KHÔNG SỬA TAY.
#pragma once
#include <stdint.h>
namespace lt {
constexpr const char* kDataHash = "fc5dd5dd";
constexpr int kSpeciesCount = 84;
constexpr int kSkillCount = 106;
constexpr int kItemCount = 14;
constexpr int kLineCount = 30;
constexpr const char* kLineKeys[kLineCount] = {"fire","water","wood","electric","earth","wind","phoenix","chutuoc","xichlong","hoasu","dragon","huyenvu","conbang","bachxa","qilin","locthan","thanhloan","moclong","tiger","loilong","loidieu","loilang","turtle","voi9nga","nghe","dialong","pegasus","phonglong","daibang","cuuvi"};
enum EffKind : uint8_t { EFF_STAT = 0, EFF_STATUS = 1, EFF_HEAL = 2, EFF_RECOIL = 3, EFF_DRAIN = 4, EFF_MULTI = 5 };
struct SpeciesDef { uint8_t id, line, stage, type, evolves_to, evolve_lvl, rarity; uint8_t base[6]; const char* name; const char* passive; };
struct SkillDef { uint8_t id, type, cat, power, acc, pp; int8_t prio; uint8_t crit; const char* name; };
struct SkillEffectDef { uint8_t skill_id, kind; int8_t a; uint8_t b, chance; };
struct LearnEntry { uint8_t lvl, skill; };
struct ItemDef { uint8_t id, kind; uint16_t price; int16_t hunger, happy, clean, health, energy; int8_t stat; uint8_t tp; const char* key; const char* name; };
constexpr SpeciesDef kSpecies[] = {
 {1,0,1,0,2,16,0,{42,46,36,63,38,59},"Embi",""},
 {2,0,2,0,3,36,0,{59,66,51,89,54,84},"Flarix",""},
 {3,0,3,0,55,70,0,{72,80,62,108,66,102},"Pyrofang",""},
 {4,1,1,1,5,16,0,{52,41,44,55,52,41},"Splashu",""},
 {5,1,2,1,6,36,0,{74,57,61,78,74,57},"Aquatter",""},
 {6,1,3,1,56,70,0,{90,70,75,95,90,70},"Tidalord",""},
 {7,2,1,2,8,16,0,{55,49,49,46,52,32},"Sproutie",""},
 {8,2,2,2,9,36,0,{78,70,70,66,74,45},"Leafawn",""},
 {9,2,3,2,57,70,0,{95,85,85,80,90,55},"Sylvarch",""},
 {10,3,1,3,11,16,0,{38,55,41,55,38,58},"Voltik",""},
 {11,3,2,3,12,36,0,{53,78,57,78,53,82},"Zapquill",""},
 {12,3,3,3,58,70,0,{65,95,70,95,65,100},"Stormhedge",""},
 {13,4,1,4,14,16,0,{58,58,70,26,38,35},"Pebbo",""},
 {14,4,2,4,15,36,0,{82,82,98,37,53,49},"Rocklin",""},
 {15,4,3,4,59,70,0,{100,100,120,45,65,60},"Terradon",""},
 {16,5,1,5,17,16,0,{41,55,32,52,44,61},"Puffwing",""},
 {17,5,2,5,18,36,0,{57,78,45,74,61,86},"Gustral",""},
 {18,5,3,5,60,70,0,{70,95,55,90,75,105},"Zephyrion",""},
 {19,6,1,0,20,16,1,{52,45,39,71,52,65},"Phượng Con","Tái Sinh: 1 lần/trận sống lại 25% HP"},
 {20,6,2,0,21,36,1,{74,64,55,101,74,92},"Hỏa Phượng","Tái Sinh: 1 lần/trận sống lại 25% HP"},
 {21,6,3,0,61,70,1,{90,78,67,123,90,112},"Phượng Hoàng","Tái Sinh: 1 lần/trận sống lại 25% HP"},
 {22,7,3,0,62,70,2,{92,92,69,149,92,126},"Chu Tước","Nam Phương Hỏa: đòn lửa +15%"},
 {23,8,3,0,63,70,1,{105,116,85,95,74,85},"Xích Long","Long Lân Nóng: bị đánh cận 20% gây bỏng"},
 {24,9,3,0,64,70,1,{106,137,95,53,74,95},"Hỏa Sư","Uy Mãnh: vào trận giảm Công địch 1 bậc"},
 {25,10,1,1,26,16,1,{60,48,48,66,54,48},"Giao Long Con","Hô Phong: đòn nước +10%"},
 {26,10,2,1,27,36,1,{85,68,68,93,76,68},"Thủy Long","Hô Phong: đòn nước +10%"},
 {27,10,3,1,65,70,1,{104,83,83,114,93,83},"Thanh Long","Hô Phong: đòn nước +10%"},
 {28,11,3,1,66,70,2,{138,75,150,86,128,43},"Huyền Vũ","Huyền Giáp: giảm 20% sát thương"},
 {29,12,3,1,67,70,1,{140,90,80,100,90,60},"Côn Bằng","Đại Dương: hồi 6% HP mỗi lượt"},
 {30,13,3,1,68,70,1,{83,73,73,124,114,93},"Bạch Xà","Mị Ảnh: 10% né đòn"},
 {31,14,1,2,32,16,1,{66,54,54,48,60,42},"Lân Con","Điềm Lành: miễn trạng thái xấu 3 lượt đầu"},
 {32,14,2,2,33,36,1,{93,76,76,68,85,60},"Ngọc Lân","Điềm Lành: miễn trạng thái xấu 3 lượt đầu"},
 {33,14,3,2,69,70,1,{114,93,93,83,104,73},"Kỳ Lân","Điềm Lành: miễn trạng thái xấu 3 lượt đầu"},
 {34,15,3,2,70,70,2,{114,72,93,124,134,83},"Cửu Sắc Lộc","Cửu Sắc: hồi 8% HP mỗi lượt"},
 {35,16,3,2,71,70,1,{82,81,71,112,92,122},"Thanh Loan","Khinh Vũ: ra đòn trước khi HP dưới 30%"},
 {36,17,3,2,72,70,1,{122,102,112,81,92,51},"Mộc Long","Căn Mạch: không bị giảm Thủ"},
 {37,18,1,3,38,16,1,{48,77,47,41,41,71},"Hổ Con","Sát Khí: chí mạng +10%"},
 {38,18,2,3,39,36,1,{68,108,66,58,58,100},"Lôi Hổ","Sát Khí: chí mạng +10%"},
 {39,18,3,3,73,70,1,{83,132,81,71,71,122},"Bạch Hổ","Sát Khí: chí mạng +10%"},
 {40,19,3,3,74,70,2,{94,105,84,137,84,116},"Lôi Long","Thiên Uy: tê liệt địch khi vào trận 30%"},
 {41,20,3,3,75,70,1,{80,80,70,120,80,130},"Lôi Điểu","Tĩnh Điện: bị đánh cận 25% gây tê"},
 {42,21,3,3,76,70,1,{80,120,70,80,70,140},"Lôi Lang","Săn Mồi: +20% lên địch bị trạng thái"},
 {43,22,1,4,44,16,1,{66,48,78,42,66,24},"Quy Con","Kim Giáp: không bị chí mạng"},
 {44,22,2,4,45,36,1,{93,68,111,60,93,34},"Thạch Quy","Kim Giáp: không bị chí mạng"},
 {45,22,3,4,77,70,1,{114,83,135,73,114,41},"Kim Quy","Kim Giáp: không bị chí mạng"},
 {46,23,3,4,78,70,2,{151,139,128,53,96,53},"Voi Chín Ngà","Trấn Sơn: đòn đầu nhận giảm 50%"},
 {47,24,3,4,79,70,1,{110,100,120,70,100,60},"Nghê Thần","Trấn Trạch: miễn giảm chỉ số"},
 {48,25,3,4,80,70,1,{120,120,110,60,80,70},"Địa Long","Độn Thổ: lượt đầu né 30%"},
 {49,26,1,5,50,16,1,{53,53,41,53,47,77},"Mã Con","Phi Hành: miễn đòn Đất 1 lần"},
 {50,26,2,5,51,36,1,{75,75,58,75,66,108},"Phong Mã","Phi Hành: miễn đòn Đất 1 lần"},
 {51,26,3,5,81,70,1,{92,92,71,92,81,132},"Thiên Mã","Phi Hành: miễn đòn Đất 1 lần"},
 {52,27,3,5,82,70,2,{93,93,83,134,93,124},"Phong Long","Cuồng Phong: Tốc +1 mỗi 3 lượt"},
 {53,28,3,5,83,70,1,{80,130,70,80,70,130},"Đại Bàng Kim Sí","Ưng Nhãn: đòn không trượt khi HP đầy"},
 {54,29,3,5,84,70,1,{86,68,77,116,97,116},"Phong Hồ Cửu Vĩ","Cửu Mệnh: 1 lần giữ lại 1 HP"},
 {55,0,4,0,0,0,0,{85,94,73,127,78,120},"Pyrofang Thần",""},
 {56,1,4,1,0,0,0,{106,83,88,112,106,83},"Tidalord Thần",""},
 {57,2,4,2,0,0,0,{112,100,100,94,106,65},"Sylvarch Thần",""},
 {58,3,4,3,0,0,0,{77,112,83,112,77,118},"Stormhedge Thần",""},
 {59,4,4,4,0,0,0,{118,118,142,53,77,71},"Terradon Thần",""},
 {60,5,4,5,0,0,0,{83,112,65,106,88,124},"Zephyrion Thần",""},
 {61,6,4,0,0,0,1,{106,92,79,145,106,132},"Phượng Hoàng Thần","Tái Sinh: 1 lần/trận sống lại 25% HP"},
 {62,7,4,0,0,0,2,{109,109,81,176,109,149},"Chu Tước Thần","Nam Phương Hỏa: đòn lửa +15%"},
 {63,8,4,0,0,0,1,{124,137,100,112,87,100},"Xích Long Thần","Long Lân Nóng: bị đánh cận 20% gây bỏng"},
 {64,9,4,0,0,0,1,{125,162,112,63,87,112},"Hỏa Sư Thần","Uy Mãnh: vào trận giảm Công địch 1 bậc"},
 {65,10,4,1,0,0,1,{123,98,98,135,110,98},"Thanh Long Thần","Hô Phong: đòn nước +10%"},
 {66,11,4,1,0,0,2,{163,88,177,101,151,51},"Huyền Vũ Thần","Huyền Giáp: giảm 20% sát thương"},
 {67,12,4,1,0,0,1,{165,106,94,118,106,71},"Côn Bằng Thần","Đại Dương: hồi 6% HP mỗi lượt"},
 {68,13,4,1,0,0,1,{98,86,86,146,135,110},"Bạch Xà Thần","Mị Ảnh: 10% né đòn"},
 {69,14,4,2,0,0,1,{135,110,110,98,123,86},"Kỳ Lân Thần","Điềm Lành: miễn trạng thái xấu 3 lượt đầu"},
 {70,15,4,2,0,0,2,{135,85,110,146,158,98},"Cửu Sắc Lộc Thần","Cửu Sắc: hồi 8% HP mỗi lượt"},
 {71,16,4,2,0,0,1,{97,96,84,132,109,144},"Thanh Loan Thần","Khinh Vũ: ra đòn trước khi HP dưới 30%"},
 {72,17,4,2,0,0,1,{144,120,132,96,109,60},"Mộc Long Thần","Căn Mạch: không bị giảm Thủ"},
 {73,18,4,3,0,0,1,{98,156,96,84,84,144},"Bạch Hổ Thần","Sát Khí: chí mạng +10%"},
 {74,19,4,3,0,0,2,{111,124,99,162,99,137},"Lôi Long Thần","Thiên Uy: tê liệt địch khi vào trận 30%"},
 {75,20,4,3,0,0,1,{94,94,83,142,94,153},"Lôi Điểu Thần","Tĩnh Điện: bị đánh cận 25% gây tê"},
 {76,21,4,3,0,0,1,{94,142,83,94,83,165},"Lôi Lang Thần","Săn Mồi: +20% lên địch bị trạng thái"},
 {77,22,4,4,0,0,1,{135,98,159,86,135,48},"Kim Quy Thần","Kim Giáp: không bị chí mạng"},
 {78,23,4,4,0,0,2,{178,164,151,63,113,63},"Voi Chín Ngà Thần","Trấn Sơn: đòn đầu nhận giảm 50%"},
 {79,24,4,4,0,0,1,{130,118,142,83,118,71},"Nghê Thần Thần","Trấn Trạch: miễn giảm chỉ số"},
 {80,25,4,4,0,0,1,{142,142,130,71,94,83},"Địa Long Thần","Độn Thổ: lượt đầu né 30%"},
 {81,26,4,5,0,0,1,{109,109,84,109,96,156},"Thiên Mã Thần","Phi Hành: miễn đòn Đất 1 lần"},
 {82,27,4,5,0,0,2,{110,110,98,158,110,146},"Phong Long Thần","Cuồng Phong: Tốc +1 mỗi 3 lượt"},
 {83,28,4,5,0,0,1,{94,153,83,94,83,153},"Đại Bàng Kim Sí Thần","Ưng Nhãn: đòn không trượt khi HP đầy"},
 {84,29,4,5,0,0,1,{101,80,91,137,114,137},"Phong Hồ Cửu Vĩ Thần","Cửu Mệnh: 1 lần giữ lại 1 HP"},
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
 {35,0,1,70,100,15,0,0,"Cánh Lửa"},
 {36,0,2,0,100,10,0,0,"Niết Vũ"},
 {37,0,1,110,90,5,0,0,"Niết Bàn Hỏa"},
 {38,0,1,25,95,15,0,0,"Chu Vũ Tiễn"},
 {39,0,2,0,100,10,0,0,"Hỏa Vực"},
 {40,0,1,130,85,5,0,0,"Thiên Hỏa Phần Thành"},
 {41,0,0,75,100,15,0,1,"Xích Long Trảo"},
 {42,0,1,80,90,10,0,0,"Long Tức"},
 {43,0,0,120,85,5,0,0,"Liệt Long Phá"},
 {44,0,2,0,100,15,0,0,"Sư Hống"},
 {45,0,0,80,95,10,0,0,"Hỏa Nha"},
 {46,0,0,120,85,5,0,0,"Phần Thiên Vồ"},
 {47,1,0,65,100,15,0,0,"Long Trảo"},
 {48,1,0,80,95,10,0,0,"Long Vẫy Đuôi"},
 {49,1,1,110,85,5,0,0,"Long Quyển Thủy"},
 {50,1,0,80,100,15,0,0,"Xà Quy Giảo"},
 {51,1,2,0,100,10,0,0,"Huyền Băng Thuẫn"},
 {52,1,1,115,90,5,0,0,"Bắc Minh Trấn Hải"},
 {53,1,0,80,95,15,0,0,"Côn Kích"},
 {54,1,1,60,100,10,0,0,"Thôn Hải"},
 {55,1,1,120,85,5,0,0,"Phù Diêu Cửu Vạn Lý"},
 {56,1,0,70,100,15,0,0,"Băng Nha"},
 {57,1,2,0,75,10,0,0,"Mê Hồn Vụ"},
 {58,1,1,110,90,5,0,0,"Thủy Mạn Kim Sơn"},
 {59,2,0,70,95,15,0,0,"Lân Cước"},
 {60,2,0,80,95,10,0,1,"Ngọc Giác Đâm"},
 {61,2,1,105,90,5,0,0,"Vạn Mộc Triều Lân"},
 {62,2,1,75,100,15,0,0,"Lộc Quang"},
 {63,2,2,0,100,10,0,0,"Hồi Xuân"},
 {64,2,1,125,90,5,0,0,"Cửu Sắc Thần Quang"},
 {65,2,1,25,95,15,0,0,"Loan Vũ"},
 {66,2,2,0,80,10,0,0,"Phong Hương"},
 {67,2,1,110,90,5,0,1,"Bích Vũ Thiên Hoa"},
 {68,2,0,60,100,15,0,0,"Đằng Trói"},
 {69,2,2,0,100,10,0,0,"Thiết Mộc Lân"},
 {70,2,0,115,90,5,0,0,"Thiên Đằng Giảo Sát"},
 {71,3,0,65,100,15,0,0,"Hổ Trảo Lôi"},
 {72,3,0,28,95,10,0,0,"Liên Hoàn Trảo"},
 {73,3,0,110,85,5,0,0,"Bạch Hổ Lôi Sát"},
 {74,3,1,85,95,15,0,0,"Lôi Tức"},
 {75,3,2,0,100,10,0,0,"Tụ Lôi"},
 {76,3,1,135,80,5,0,0,"Cửu Thiên Lôi Kiếp"},
 {77,3,1,75,100,15,0,0,"Lôi Vũ"},
 {78,3,0,40,100,10,1,0,"Điện Tốc"},
 {79,3,1,115,85,5,0,0,"Sấm Động Trời Nam"},
 {80,3,0,70,100,15,0,0,"Lôi Nha"},
 {81,3,2,0,100,10,0,0,"Ảnh Bộ"},
 {82,3,0,105,95,5,1,0,"Thiên Lang Thiểm"},
 {83,4,0,70,100,15,0,0,"Thiết Giáp Húc"},
 {84,4,0,85,90,10,0,0,"Xoay Mai"},
 {85,4,0,110,85,5,0,1,"Nỏ Thần"},
 {86,4,0,28,95,15,0,0,"Cửu Ngà Đâm"},
 {87,4,2,0,100,10,0,0,"Tượng Hống"},
 {88,4,0,130,85,5,0,0,"Sơn Băng Địa Liệt"},
 {89,4,0,75,100,15,0,0,"Nghê Vồ"},
 {90,4,2,0,100,10,0,0,"Trấn Hồn"},
 {91,4,0,115,90,5,0,0,"Thạch Ấn Giáng"},
 {92,4,0,75,95,15,0,0,"Liệt Địa"},
 {93,4,1,55,100,10,0,0,"Sa Bạo"},
 {94,4,0,120,85,5,0,0,"Địa Long Phiên Thân"},
 {95,5,0,65,100,15,0,0,"Thiên Mã Cước"},
 {96,5,0,55,100,10,1,0,"Đạp Vân"},
 {97,5,1,100,90,5,0,0,"Cuồng Phong Vũ"},
 {98,5,1,80,100,15,0,1,"Phong Nhận"},
 {99,5,2,0,100,10,0,0,"Long Toàn"},
 {100,5,1,130,85,5,0,0,"Thái Hư Long Quyển"},
 {101,5,0,80,100,15,0,1,"Kim Trảo"},
 {102,5,2,0,100,10,0,0,"Lượn Gió"},
 {103,5,0,120,90,5,0,0,"Kim Sí Trảm"},
 {104,5,1,28,95,15,0,0,"Vĩ Phong"},
 {105,5,2,0,100,10,0,0,"Huyễn Ảnh"},
 {106,5,1,115,90,5,0,0,"Cửu Vĩ Thiên Toàn"},
};
constexpr int kSkillEffectCount = 88;
constexpr SkillEffectDef kSkillEffects[] = {
 {2,EFF_STAT,-1,8,100},
 {3,EFF_HEAL,0,50,100},
 {4,EFF_STAT,1,0,100},
 {4,EFF_STAT,1,2,100},
 {5,EFF_STATUS,1,0,10},
 {6,EFF_STAT,-1,9,100},
 {7,EFF_RECOIL,0,25,100},
 {8,EFF_STATUS,1,0,40},
 {9,EFF_STAT,-1,2,100},
 {11,EFF_STAT,1,1,100},
 {11,EFF_STAT,1,3,100},
 {14,EFF_STAT,-1,12,100},
 {16,EFF_STATUS,3,0,100},
 {18,EFF_DRAIN,0,50,100},
 {19,EFF_STAT,-1,4,100},
 {20,EFF_STATUS,2,0,10},
 {21,EFF_STAT,1,2,100},
 {21,EFF_STAT,1,3,100},
 {22,EFF_STATUS,2,0,20},
 {23,EFF_MULTI,2,4,100},
 {24,EFF_STATUS,2,0,30},
 {26,EFF_STAT,2,1,100},
 {27,EFF_STAT,-1,12,20},
 {28,EFF_STAT,1,0,100},
 {28,EFF_STAT,1,1,100},
 {29,EFF_STAT,-1,4,100},
 {31,EFF_STAT,1,4,100},
 {34,EFF_STAT,-1,12,30},
 {35,EFF_STATUS,1,0,10},
 {36,EFF_HEAL,0,50,100},
 {37,EFF_DRAIN,0,30,100},
 {38,EFF_MULTI,2,4,100},
 {39,EFF_STAT,2,2,100},
 {40,EFF_STAT,-1,2,100},
 {42,EFF_STATUS,1,0,30},
 {43,EFF_RECOIL,0,25,100},
 {44,EFF_STAT,-1,8,100},
 {45,EFF_STATUS,1,0,20},
 {46,EFF_RECOIL,0,25,100},
 {48,EFF_STATUS,2,0,20},
 {49,EFF_STAT,-1,12,100},
 {50,EFF_STAT,-1,8,30},
 {51,EFF_STAT,1,1,100},
 {51,EFF_STAT,1,3,100},
 {52,EFF_STAT,-1,8,100},
 {54,EFF_DRAIN,0,50,100},
 {55,EFF_STAT,1,4,100},
 {56,EFF_STATUS,2,0,10},
 {57,EFF_STATUS,3,0,100},
 {61,EFF_DRAIN,0,30,100},
 {62,EFF_STAT,-1,10,100},
 {63,EFF_HEAL,0,60,100},
 {65,EFF_MULTI,2,4,100},
 {66,EFF_STATUS,3,0,100},
 {68,EFF_STAT,-1,12,100},
 {69,EFF_STAT,2,1,100},
 {70,EFF_DRAIN,0,25,100},
 {71,EFF_STATUS,2,0,20},
 {72,EFF_MULTI,2,4,100},
 {73,EFF_STATUS,2,0,30},
 {74,EFF_STATUS,2,0,20},
 {75,EFF_STAT,1,2,100},
 {75,EFF_STAT,1,4,100},
 {76,EFF_STAT,-1,2,100},
 {79,EFF_STATUS,2,0,20},
 {80,EFF_STATUS,2,0,10},
 {81,EFF_STAT,2,4,100},
 {84,EFF_RECOIL,0,25,100},
 {86,EFF_MULTI,3,5,100},
 {87,EFF_STAT,1,0,100},
 {87,EFF_STAT,1,1,100},
 {88,EFF_STAT,-1,4,100},
 {89,EFF_STAT,-1,9,100},
 {90,EFF_STAT,-1,8,100},
 {90,EFF_STAT,-1,10,100},
 {91,EFF_STATUS,2,0,30},
 {93,EFF_STAT,-1,12,100},
 {94,EFF_RECOIL,0,20,100},
 {97,EFF_STAT,-1,12,100},
 {99,EFF_STAT,1,2,100},
 {99,EFF_STAT,1,4,100},
 {102,EFF_STAT,1,0,100},
 {102,EFF_STAT,1,4,100},
 {103,EFF_RECOIL,0,20,100},
 {104,EFF_MULTI,2,5,100},
 {105,EFF_STAT,1,4,100},
 {105,EFF_STAT,1,3,100},
 {106,EFF_STAT,-1,9,100},
};
constexpr int kMaxLearn = 9;
constexpr LearnEntry kLearnset[kLineCount][kMaxLearn] = {
 {{1,1},{1,5},{5,6},{9,2},{14,7},{20,3},{24,8},{30,4},{36,9}},
 {{1,1},{1,10},{5,11},{9,2},{14,12},{20,3},{24,13},{30,4},{36,14}},
 {{1,1},{1,15},{5,16},{9,2},{14,17},{20,3},{24,18},{30,4},{36,19}},
 {{1,1},{1,20},{5,21},{9,2},{14,22},{20,3},{24,23},{30,4},{36,24}},
 {{1,1},{1,25},{5,26},{9,2},{14,27},{20,3},{24,28},{30,4},{36,29}},
 {{1,1},{1,30},{5,31},{9,2},{14,32},{20,3},{24,33},{30,4},{36,34}},
 {{1,1},{1,35},{5,6},{9,2},{20,3},{24,36},{30,4},{36,37}},
 {{1,1},{1,38},{5,6},{9,2},{20,3},{24,39},{30,4},{36,40}},
 {{1,1},{1,41},{5,6},{9,2},{20,3},{24,42},{30,4},{36,43}},
 {{1,1},{1,44},{5,6},{9,2},{20,3},{24,45},{30,4},{36,46}},
 {{1,1},{1,47},{5,11},{9,2},{20,3},{24,48},{30,4},{36,49}},
 {{1,1},{1,50},{5,11},{9,2},{20,3},{24,51},{30,4},{36,52}},
 {{1,1},{1,53},{5,11},{9,2},{20,3},{24,54},{30,4},{36,55}},
 {{1,1},{1,56},{5,11},{9,2},{20,3},{24,57},{30,4},{36,58}},
 {{1,1},{1,59},{5,16},{9,2},{20,3},{24,60},{30,4},{36,61}},
 {{1,1},{1,62},{5,16},{9,2},{20,3},{24,63},{30,4},{36,64}},
 {{1,1},{1,65},{5,16},{9,2},{20,3},{24,66},{30,4},{36,67}},
 {{1,1},{1,68},{5,16},{9,2},{20,3},{24,69},{30,4},{36,70}},
 {{1,1},{1,71},{5,21},{9,2},{20,3},{24,72},{30,4},{36,73}},
 {{1,1},{1,74},{5,21},{9,2},{20,3},{24,75},{30,4},{36,76}},
 {{1,1},{1,77},{5,21},{9,2},{20,3},{24,78},{30,4},{36,79}},
 {{1,1},{1,80},{5,21},{9,2},{20,3},{24,81},{30,4},{36,82}},
 {{1,1},{1,83},{5,26},{9,2},{20,3},{24,84},{30,4},{36,85}},
 {{1,1},{1,86},{5,26},{9,2},{20,3},{24,87},{30,4},{36,88}},
 {{1,1},{1,89},{5,26},{9,2},{20,3},{24,90},{30,4},{36,91}},
 {{1,1},{1,92},{5,26},{9,2},{20,3},{24,93},{30,4},{36,94}},
 {{1,1},{1,95},{5,31},{9,2},{20,3},{24,96},{30,4},{36,97}},
 {{1,1},{1,98},{5,31},{9,2},{20,3},{24,99},{30,4},{36,100}},
 {{1,1},{1,101},{5,31},{9,2},{20,3},{24,102},{30,4},{36,103}},
 {{1,1},{1,104},{5,31},{9,2},{20,3},{24,105},{30,4},{36,106}},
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
constexpr int kLevelCap = 100;
constexpr int kStage2Lvl = 16;
constexpr int kStage3Lvl = 36;
constexpr int kStage4Lvl = 70;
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
constexpr int kHatchWeightThuong = 80;
constexpr int kHatchWeightHiem = 15;
constexpr int kHatchWeightCucHiem = 5;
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
