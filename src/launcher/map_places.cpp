#include "launcher/maps.h"
#include "maps/places.h"
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace launcher::maps {

namespace {

const Place kSn1Places[] = {
    {0, "Lifepod 12", "Bulb Zone, 272 m deep", 1116.8f, -271.8f, 566.3f},
    {0, "Lifepod 13", "Mushroom Forest, 185 m deep", -926.0f, -184.8f, 507.5f},
    {0, "Lifepod 17", "Grassy Plateaus, 99 m deep", -515.6f, -98.8f, -56.2f},
    {0, "Lifepod 19", "Sparse Reef, 299 m deep", -808.7f, -299.3f, -872.5f},
    {0, "Lifepod 2", "Blood Kelp Trench, 501 m deep", -480.3f, -501.5f, 1322.6f},
    {0, "Lifepod 3", "Kelp Forest, 23 m deep", -33.1f, -23.0f, 409.5f},
    {0, "Lifepod 4", "Crash Zone, at the surface", 712.6f, 0.2f, 161.2f},
    {0, "Lifepod 6", "Grassy Plateaus, 117 m deep", 363.4f, -116.7f, 309.7f},
    {0, "Lifepod 7", "Crag Field, 183 m deep", -55.6f, -182.6f, -1039.1f},
    {1, "Wreck", "Blood Kelp Zone, 341 m deep", -1213.9f, -341.1f, -375.5f},
    {1, "Wreck", "Dunes, 331 m deep", -1418.4f, -330.6f, 727.9f},
    {1, "Wreck", "Dunes, 224 m deep", -1209.1f, -224.0f, 1.3f},
    {1, "Wreck", "Dunes, 355 m deep", -1614.2f, -354.6f, 91.8f},
    {1, "Wreck", "Grand Reef, 246 m deep", -270.0f, -245.6f, -779.7f},
    {1, "Wreck", "Grand Reef, 440 m deep", -893.7f, -439.6f, -1426.5f},
    {1, "Wreck", "Grassy Plateaus, 109 m deep", 317.0f, -109.2f, 440.0f},
    {1, "Wreck", "Grassy Plateaus, 130 m deep", -393.5f, -129.8f, 641.5f},
    {1, "Wreck", "Grassy Plateaus, 128 m deep", -34.0f, -128.2f, -618.3f},
    {1, "Wreck", "Grassy Plateaus, 109 m deep", -423.5f, -109.3f, -259.5f},
    {1, "Wreck", "Grassy Plateaus, 87 m deep", -635.5f, -86.7f, -12.8f},
    {1, "Wreck", "Grassy Plateaus, 111 m deep", -372.5f, -110.8f, 477.6f},
    {1, "Wreck", "Grassy Plateaus, 95 m deep", 177.8f, -94.6f, -504.5f},
    {1, "Wreck", "Grassy Plateaus, 103 m deep", -523.0f, -103.3f, -197.9f},
    {1, "Wreck", "Grassy Plateaus, 114 m deep", 329.1f, -113.6f, 215.1f},
    {1, "Wreck", "Grassy Plateaus, 97 m deep", 269.4f, -96.7f, 68.4f},
    {1, "Wreck", "Kelp Forest, 25 m deep", 67.3f, -25.5f, 393.7f},
    {1, "Wreck", "Kelp Forest, 76 m deep", -314.4f, -76.0f, 249.0f},
    {1, "Wreck", "Bulb Zone, 223 m deep", 1310.4f, -222.7f, 572.4f},
    {1, "Wreck", "Bulb Zone, 188 m deep", 914.5f, -187.7f, 628.9f},
    {1, "Wreck", "Mountains, 284 m deep", 1069.9f, -284.0f, 1345.9f},
    {1, "Wreck", "Mountains, 361 m deep", 695.1f, -361.3f, 1210.1f},
    {1, "Wreck", "Mushroom Forest, 120 m deep", -645.0f, -120.2f, 773.2f},
    {1, "Wreck", "Safe Shallows, 27 m deep", -46.6f, -27.3f, -401.5f},
    {1, "Wreck", "Safe Shallows, 23 m deep", 384.8f, -22.6f, -194.5f},
    {1, "Wreck", "Safe Shallows, 24 m deep", 28.6f, -24.2f, 294.8f},
    {1, "Wreck", "Safe Shallows, 34 m deep", 309.8f, -33.8f, -110.8f},
    {1, "Wreck", "Safe Shallows, 23 m deep", 61.1f, -23.0f, -89.7f},
    {1, "Wreck", "Safe Shallows, 36 m deep", 82.8f, -36.2f, 109.6f},
    {1, "Wreck", "Safe Shallows, 32 m deep", -157.5f, -31.7f, -229.5f},
    {1, "Wreck", "Safe Shallows, 24 m deep", 166.1f, -24.2f, -235.2f},
    {1, "Wreck", "Sparse Reef, 213 m deep", -786.4f, -213.4f, -715.2f},
    {1, "Wreck", "Sea Treader's Path, 173 m deep", -1132.4f, -172.6f, -729.4f},
    {1, "Wreck", "Underwater Islands, 191 m deep", -114.9f, -191.3f, 867.9f},
    {2, "Degasi base", "Floating Island", -752.1f, 15.1f, -1109.2f},
    {2, "Degasi base", "Floating Island", -801.7f, 77.9f, -1044.2f},
    {2, "Degasi base", "Floating Island", -708.6f, 75.9f, -1161.0f},
    {2, "Degasi base", "Jellyshroom Cave, 264 m deep", 111.3f, -264.4f, -372.8f},
    {2, "Degasi base", "Deep Grand Reef, 509 m deep", -641.9f, -509.0f, -943.7f},
    {2, "Degasi site", "Jellyshroom Cave, 241 m deep", 19.6f, -241.4f, -259.2f},
    {2, "Degasi site", "Jellyshroom Cave, 246 m deep", -263.9f, -245.8f, -225.0f},
    {2, "Degasi site", "Jellyshroom Cave, 253 m deep", -540.2f, -253.4f, -86.3f},
    {2, "Degasi site", "Jellyshroom Cave, 231 m deep", -393.1f, -231.4f, -110.1f},
    {3, "Quarantine Enforcement Platform", "Mountain Island, Mountains, 71 m deep", 361.9f, -71.2f, 1082.4f},
    {3, "Disease Research Facility", "Lost River, Kelp Forest, 815 m deep", -262.5f, -815.2f, 300.2f},
    {3, "Alien Thermal Plant", "Lava Castle, Safe Shallows, 1215 m deep", -50.0f, -1214.8f, 110.5f},
    {3, "Primary Containment Facility", "Lava Lakes, Kelp Forest, 1424 m deep", 230.0f, -1423.8f, -283.9f},
    {3, "Sanctuary", "Sparse Reef, 312 m deep", -895.5f, -311.6f, -838.1f},
    {3, "Sanctuary", "Dunes, 400 m deep", -1224.2f, -400.4f, 1057.9f},
    {3, "Sanctuary", "Blood Kelp Trench, 564 m deep", -642.9f, -563.5f, 1485.5f},
    {3, "Laboratory cache", "Lost River, Sea Treader's Path, 687 m deep", -1112.3f, -687.3f, -695.5f},
    {4, "Alien arch", "Mushroom Forest, 244 m deep", -744.8f, -243.9f, 437.8f},
    {4, "Alien arch", "Bulb Zone, 305 m deep", 1370.1f, -304.8f, 694.6f},
    {4, "Alien arch", "Crag Field, 281 m deep", -49.7f, -281.0f, -1230.4f},
    {4, "Alien arch", "Mushroom Forest, 614 m deep", -883.1f, -614.0f, 1031.0f},
    {4, "Alien arch", "Grand Reef, at the surface", -662.5f, 1.5f, -1064.3f},
    {4, "Alien arch", "Mountains, at the surface", 346.5f, 60.0f, 888.0f},
    {5, "Aurora", "Crash Zone, the crashed ship", 990.0f, 10.0f, 20.0f},
    {5, "Giant Mushroom Tree", "Mushroom Forest", -869.2f, 0.0f, 591.1f},
    {5, "Floating Island", "Sparse Reef", -831.9f, 0.0f, -990.8f},
    {5, "Secret Cave", "Mushroom Forest", 742.2f, 0.0f, 573.0f},
    {5, "Coral Arch", "Grand Reef", -1028.9f, 0.0f, -1116.2f},
    {5, "Balancing Rock", "Grand Reef", -593.1f, 0.0f, -1447.9f},
    {5, "Huge Koosh", "Bulb Zone", 1232.9f, 0.0f, 577.1f},
    {5, "Huge Pillar", "Grassy Plateaus", -858.1f, 0.0f, -29.9f},
};

const Place kSotfPlaces[] = {
    {0, "Cave A entrance", "", -421.3f, 13.1f, 1518.6f},
    {0, "Cave A exit", "", -325.1f, 2.4f, 1515.7f},
    {0, "Cave B entrance", "", -1110.0f, 126.9f, -174.6f},
    {0, "Cave B exit", "", -1253.3f, 151.7f, -303.1f},
    {0, "Cave C entrance", "", -531.0f, 196.4f, 126.3f},
    {0, "Cave C exit", "", -602.8f, 182.1f, 70.7f},
    {0, "Cave D entrance", "", 963.7f, 251.8f, -428.8f},
    {0, "Cave D entrance", "", -529.2f, 283.7f, -627.7f},
    {0, "Cave D entrance", "", -636.8f, 196.0f, -1047.2f},
    {0, "Cave E entrance", "", 1498.0f, 156.9f, 481.0f},
    {0, "Cave F entrance", "", 1288.6f, 171.8f, 587.9f},
    {0, "Cave F exit", "", 1482.3f, 76.8f, 745.6f},
    {0, "Cave G entrance", "", 1688.4f, 15.9f, 1025.5f},
    {0, "Cave G exit", "", 1802.7f, -2.4f, 1096.0f},
    {0, "Cave H entrance", "", 1248.2f, 193.5f, 304.1f},
    {1, "Snow cave A", "In the mountains", -135.0f, 408.3f, -91.4f},
    {1, "Snow cave B", "In the mountains", -106.2f, 394.6f, -1059.6f},
    {1, "Snow cave C", "In the mountains", 432.3f, 517.0f, -210.7f},
    {2, "Maintenance bunker A", "Hatch", -477.8f, 85.3f, 711.2f},
    {2, "Maintenance bunker B", "Hatch", -1134.4f, 278.1f, -1100.9f},
    {2, "Maintenance bunker C", "Hatch", 1109.7f, 127.5f, 1007.6f},
    {2, "Entertainment bunker", "Entrance", -1190.1f, 62.0f, 119.0f},
    {2, "Entertainment bunker", "Exit", -1003.1f, 80.7f, 118.8f},
    {2, "Food bunker", "Entrance", -1013.6f, 97.8f, 1025.6f},
    {2, "Food bunker", "Exit", -708.4f, 48.4f, 1093.7f},
    {2, "Residential bunker", "Entrance", 1241.7f, 240.4f, -658.7f},
    {2, "Residential bunker", "Exit", 1139.3f, 241.1f, -534.6f},
    {2, "Luxury bunker", "Entrance", 1749.2f, 39.5f, 552.9f},
    {3, "Abandoned village", "", 1428.3f, 87.9f, 843.6f},
    {3, "Abandoned village", "", 44.8f, 233.5f, -1519.8f},
    {3, "Abandoned village", "", 1467.1f, 87.3f, 677.3f},
    {3, "Abandoned village", "", 1567.8f, 40.9f, 889.1f},
    {3, "Abandoned village", "", 1731.0f, 47.9f, -1217.4f},
    {3, "Abandoned village", "", 1382.1f, 216.6f, -689.1f},
    {3, "Abandoned village", "", 1571.6f, 188.9f, -399.5f},
    {3, "Abandoned village", "", 699.9f, 68.2f, -1529.1f},
    {3, "Abandoned village", "", 1604.5f, 25.9f, -1707.1f},
    {3, "Abandoned village", "", 1031.8f, 35.2f, -1602.1f},
    {4, "Cannibal village", "", -159.7f, 74.8f, 1051.3f},
    {4, "Cannibal village", "", -738.9f, 133.8f, 27.0f},
    {4, "Cannibal village", "", -1568.8f, 44.9f, -1660.3f},
    {4, "Cannibal village", "", -1322.8f, 177.9f, -484.1f},
    {4, "Cannibal village", "", -481.6f, 128.2f, 488.8f},
    {4, "Cannibal village", "", -1471.5f, 79.6f, 1117.3f},
    {4, "Cannibal village", "", -1569.9f, 76.0f, -820.1f},
    {4, "Cannibal village", "", -761.8f, 96.4f, 766.0f},
    {4, "Cannibal village", "", -1512.8f, 39.4f, 824.0f},
    {4, "Cannibal village", "", -843.5f, 82.2f, 1018.9f},
    {4, "Cannibal village", "", 222.6f, 97.3f, 1138.8f},
    {4, "Cannibal village", "", 45.0f, 84.3f, 1379.0f},
    {4, "Cannibal village", "", -200.6f, 111.4f, 875.8f},
    {4, "Cannibal village", "", -1146.0f, 62.6f, 452.0f},
    {4, "Cannibal village", "", -1639.4f, 107.6f, -176.2f},
    {4, "Cannibal village", "", -1394.8f, 175.8f, -458.3f},
    {4, "Cannibal village", "", -1349.0f, 252.2f, -834.5f},
    {4, "Cannibal village", "", -1155.3f, 259.9f, -1212.8f},
    {4, "Cannibal village", "", 1775.7f, 15.3f, -29.3f},
    {4, "Cannibal village", "", 1800.9f, 15.3f, -68.4f},
    {4, "Cannibal village", "", 1851.8f, 15.3f, 136.8f},
    {4, "Cannibal village", "", -968.4f, 272.8f, -782.4f},
    {4, "Cannibal village", "", 259.8f, 16.7f, 1475.7f},
    {4, "Cannibal village", "", 1357.6f, 118.7f, -152.7f},
    {4, "Cannibal village", "", 1403.3f, 118.7f, -120.8f},
    {4, "Cannibal village", "", 1056.4f, 245.4f, -921.7f},
    {4, "Cannibal village", "", -1774.6f, 16.0f, -1597.3f},
    {4, "Cannibal village", "", -847.6f, 111.7f, 151.8f},
    {4, "Cannibal village", "", 601.1f, 306.5f, -1013.7f},
    {4, "Cannibal village", "", 1570.1f, 153.0f, -633.2f},
    {4, "Cannibal village", "", 482.1f, 29.8f, -1705.2f},
    {4, "Cannibal village", "", -1212.6f, 50.1f, 660.2f},
    {4, "Cannibal village", "", 1210.9f, 62.8f, -1663.3f},
    {4, "Cannibal village", "", 1521.4f, 17.5f, -1588.1f},
    {4, "Cannibal village", "", 1492.5f, 49.3f, 946.7f},
    {4, "Cannibal village", "", 1150.1f, 144.8f, 705.6f},
    {4, "Cannibal village", "", 1747.1f, 35.2f, 807.2f},
    {4, "Cannibal village", "", 707.1f, 284.8f, 823.8f},
    {4, "Cannibal village", "", 632.3f, 37.6f, -1658.3f},
    {4, "Cannibal village", "", 932.4f, 137.9f, -1265.2f},
    {4, "Cannibal village", "", 881.2f, 160.6f, -1228.3f},
    {4, "Cannibal village", "", 1458.0f, 66.8f, -1332.1f},
    {4, "Cannibal village", "", -1092.8f, 93.4f, 1282.3f},
    {4, "Cannibal village", "", 297.8f, 308.0f, -1232.8f},
    {4, "Cannibal village", "", 642.7f, 304.9f, -789.8f},
    {4, "Cannibal village", "", -651.4f, 70.2f, 1501.5f},
    {4, "Cannibal village", "", -603.3f, 80.4f, 880.7f},
    {4, "Cannibal village", "", -1139.9f, 278.5f, -1078.0f},
    {4, "Cannibal village", "", -1195.1f, 241.4f, -1680.7f},
};

const Place kTfPlaces[] = {
    {0, "Artifact Cave", "", 0.6513f, 0.0f, 0.0173f},
    {0, "Chasm Cave", "", 0.3813f, 0.0f, 0.2921f},
    {0, "Ledge Cave", "", 0.5306f, 0.0f, 0.4213f},
    {0, "Wet Cave", "", 0.7165f, 0.0f, 0.5145f},
    {0, "Kanji Cave", "", 0.0816f, 0.0f, 0.5347f},
    {0, "Lawyer Cave", "", 0.2418f, 0.0f, 0.5490f},
    {0, "Dead Cave", "", 0.5479f, 0.0f, 0.6630f},
    {0, "Submerged Cave", "", 0.3348f, 0.0f, 0.7054f},
    {0, "Hanging Cave", "", 0.6353f, 0.0f, 0.8300f},
    {0, "Coaster Cave", "", 0.8848f, 0.0f, 0.8282f},
    {0, "Baby Cave", "", 0.5005f, 0.0f, 0.8862f},
    {0, "Shipwreck Cave", "", 0.1571f, 0.0f, 0.9354f},
    {1, "Sinkhole", "", 0.4504f, 0.0f, 0.5070f},
};

const Place kSn2Places[] = {
    {0, "Alien Ruins", "127 m deep", -2091.3f, -126.6f, 4258.3f},
    {0, "Blackbox - Anita (depth 20m)", "21 m deep", -3301.1f, -20.6f, 4190.8f},
    {0, "Blackbox - Anita (depth 380m)", "381 m deep", -1619.4f, -381.3f, 4274.2f},
    {0, "Blackbox - Chap (depth 40m)", "43 m deep", -3216.9f, -42.7f, 4484.9f},
    {0, "Blackbox - Iso (depth 95m - abducted)", "93 m deep", -1606.9f, -93.1f, 4596.6f},
    {0, "Blackbox - Quaker (depth 50m)", "50 m deep", -3359.1f, -49.6f, 3949.1f},
    {0, "Blackbox - Ruby (depth 295m - abandoned her Tadpole)", "295 m deep", -1998.7f, -295.4f, 4548.6f},
    {0, "Blackbox - Ruby (depth 50m - attacked by predator)", "47 m deep", -3134.6f, -47.1f, 4013.3f},
    {0, "Blackbox - Singh (depth 205m - unknown attacker)", "204 m deep", -1356.2f, -203.9f, 4532.0f},
    {0, "Blackbox - Unknown (depth 580m)", "583 m deep", -3392.7f, -582.6f, 4466.5f},
    {0, "Blackbox - Wander (depth 70m - in a viral bloom)", "69 m deep", -3575.5f, -69.4f, 4448.0f},
    {0, "Blackbox - Zip (depth 305m)", "242 m deep", -2999.2f, -242.5f, 4509.7f},
    {0, "Blackbox - Zip (depth 475m - electrical hazard)", "472 m deep", -1370.1f, -471.7f, 3957.0f},
    {0, "Blackbox Cluster", "233 m deep", -3001.4f, -232.9f, 4533.2f},
    {0, "Blackbox with special access key", "296 m deep", -3031.3f, -295.6f, 4504.6f},
    {0, "Camp One", "11 m deep", -3249.1f, -10.6f, 4092.8f},
    {0, "Distress Signal", "125 m deep", -2879.0f, -125.4f, 4508.5f},
    {0, "Hot Cave Basecamp", "209 m deep", -3068.9f, -209.1f, 4605.8f},
    {0, "Investigate Tadpole Pens", "145 m deep", -2697.5f, -144.8f, 4327.9f},
    {0, "Old Habitat", "44 m deep", -3371.9f, -44.0f, 3967.5f},
    {0, "Power Plant Needle", "419 m deep", -1663.8f, -418.6f, 4375.2f},
    {0, "Welcome Center", "8 m deep", -3327.7f, -7.6f, 4391.8f},
    {0, "Wu \"Wu\" Lianghai", "56 m deep", -3374.7f, -56.5f, 3934.2f},
    {1, "Lifepod", "near the surface", -3371.9f, 1.0f, 4334.1f},
    {2, "Black box", "21 m deep", -3301.1f, -20.6f, 4190.8f},
    {2, "Black box", "46 m deep", -3271.8f, -46.2f, 3943.6f},
    {2, "Black box", "215 m deep", -1362.0f, -215.2f, 4502.5f},
    {2, "Black box", "204 m deep", -1355.8f, -204.4f, 4532.6f},
    {2, "Black box", "208 m deep", -1339.2f, -208.2f, 4501.6f},
    {3, "Supply crate", "21 m deep", -3499.6f, -20.6f, 4408.8f},
    {3, "Supply crate", "21 m deep", -3497.5f, -20.6f, 4401.6f},
    {3, "Supply crate", "26 m deep", -3430.4f, -25.7f, 4170.1f},
    {3, "Supply crate", "28 m deep", -3416.9f, -27.7f, 4186.5f},
    {3, "Supply crate", "20 m deep", -3390.9f, -20.3f, 4289.9f},
    {3, "Supply crate", "29 m deep", -3369.3f, -29.2f, 4446.6f},
    {3, "Supply crate", "88 m deep", -3369.3f, -87.9f, 4566.8f},
    {3, "Supply crate", "91 m deep", -3362.6f, -90.7f, 4569.3f},
    {3, "Supply crate", "28 m deep", -3359.9f, -27.9f, 4458.8f},
    {3, "Supply crate", "30 m deep", -3354.1f, -30.4f, 4213.6f},
    {3, "Supply crate", "32 m deep", -3267.7f, -32.2f, 4270.5f},
    {3, "Supply crate", "40 m deep", -3252.8f, -39.8f, 4400.1f},
    {3, "Supply crate", "41 m deep", -3250.2f, -41.0f, 4393.7f},
    {3, "Supply crate", "28 m deep", -3204.0f, -27.7f, 4303.8f},
    {3, "Supply crate", "15 m deep", -3186.0f, -15.4f, 4275.6f},
    {3, "Supply crate", "31 m deep", -3170.7f, -31.2f, 4431.7f},
    {3, "Supply crate", "31 m deep", -3169.2f, -31.2f, 4431.1f},
    {3, "Supply crate", "61 m deep", -3150.9f, -60.7f, 4198.2f},
    {3, "Supply crate", "110 m deep", -2788.1f, -109.9f, 4379.0f},
    {3, "Supply crate", "330 m deep", -1217.7f, -330.0f, 4218.7f},
    {4, "Supply locker", "86 m deep", -3525.0f, -85.5f, 4579.5f},
    {4, "Supply locker", "28 m deep", -3443.5f, -28.2f, 4163.2f},
    {4, "Supply locker", "89 m deep", -3380.9f, -88.8f, 4134.6f},
    {4, "Supply locker", "32 m deep", -3269.5f, -32.1f, 4270.0f},
    {4, "Supply locker", "14 m deep", -3253.3f, -14.2f, 4082.0f},
    {4, "Supply locker", "48 m deep", -3241.9f, -47.6f, 3971.5f},
    {4, "Supply locker", "33 m deep", -3202.3f, -32.8f, 4018.3f},
    {4, "Supply locker", "46 m deep", -3095.2f, -46.2f, 4180.7f},
    {4, "Supply locker", "212 m deep", -3079.9f, -212.4f, 4598.8f},
    {4, "Supply locker", "48 m deep", -3036.6f, -47.8f, 4355.6f},
    {4, "Supply locker", "110 m deep", -2783.8f, -109.9f, 4385.0f},
    {4, "Supply locker", "138 m deep", -2097.3f, -138.4f, 4254.1f},
    {5, "Quartz chip", "26 m deep", -3356.6f, -26.2f, 4447.4f},
    {5, "Quartz chip", "30 m deep", -3354.6f, -29.5f, 4212.3f},
    {5, "Quartz chip", "17 m deep", -3322.5f, -16.7f, 4402.1f},
    {5, "Quartz chip", "10 m deep", -3317.3f, -9.6f, 4262.5f},
    {5, "Quartz chip", "32 m deep", -3271.8f, -31.6f, 4271.9f},
    {5, "Quartz chip", "39 m deep", -3209.7f, -38.8f, 4291.6f},
    {5, "Quartz chip", "23 m deep", -3205.7f, -23.0f, 4205.6f},
    {5, "Quartz chip", "224 m deep", -2223.3f, -224.3f, 4441.7f},
    {5, "Quartz chip", "196 m deep", -2145.2f, -195.8f, 4439.6f},
    {5, "Quartz chip", "372 m deep", -1445.3f, -372.3f, 4021.1f},
    {6, "Terminal", "10 m deep", -3327.5f, -9.8f, 4391.8f},
    {6, "Terminal", "140 m deep", -2097.0f, -139.8f, 4277.2f},
};

const Area kSn1Areas[] = {
    {"Safe Shallows", -61.8f, -9.8f, 165.1f},
    {"Kelp Forest", 190.1f, 622.2f, 133.1f},
    {"Crash Zone", 897.8f, -593.9f, 601.7f},
    {"Grassy Plateaus", -593.9f, -118.0f, 203.6f},
    {"Mushroom Forest", -870.0f, 550.1f, 256.0f},
    {"Grand Reef", -638.2f, -1386.1f, 403.9f},
    {"Bulb Zone", 1101.8f, 634.1f, 279.3f},
    {"Dunes", -1466.0f, 233.9f, 315.0f},
    {"Mountains", 722.1f, 1322.2f, 418.6f},
    {"Underwater Islands", -154.0f, 942.1f, 260.9f},
    {"Blood Kelp Zone", -990.0f, -537.8f, 86.4f},
    {"Sparse Reef", -666.0f, -682.0f, 231.0f},
    {"Sea Treader's Path", -1390.2f, -657.8f, 286.7f},
    {"Blood Kelp Trench", -570.2f, 1413.9f, 339.6f},
    {"Crag Field", 333.8f, -1406.2f, 247.0f},
    {"Crash Zone", 1286.1f, -186.0f, 404.3f},
    {"Dunes", -1493.8f, 793.8f, 282.2f},
    {"Grand Reef", -1194.0f, -1286.1f, 264.2f},
    {"Mountains", 1254.2f, 1497.9f, 227.3f},
    {"Mushroom Forest", 634.1f, 374.0f, 201.1f},
    {"Grassy Plateaus", 321.9f, 170.0f, 163.0f},
    {"Bulb Zone", 1538.0f, 990.0f, 156.9f},
    {"Crag Field", -90.1f, -981.8f, 132.3f},
};

const Place kGtavPlaces[] = {
    {0, "Michael's house", "", -827.1f, 70.5f, 176.4f},
    {0, "Franklin's house", "", 10.9f, 175.4f, 545.7f},
    {0, "Franklin's old house", "", -18.0f, 30.5f, -1456.9f},
    {0, "Trevor's trailer", "", 1982.1f, 32.4f, 3829.4f},
    {0, "Floyd's apartment", "", -1157.1f, 4.2f, -1512.7f},
    {0, "Trevor's office in the strip club", "", 96.2f, 29.3f, -1290.7f},
    {0, "Lester's house", "", 1273.9f, 54.8f, -1719.3f},
    {0, "Devin Weston's house", "", -2639.9f, 160.1f, 1866.8f},
    {6, "Vanilla Unicorn strip club", "", 126.1f, 29.3f, -1278.6f},
    {6, "Yellow Jack Inn", "", 1986.2f, 47.2f, 3054.3f},
    {1, "Ammu-Nation", "Little Seoul", -662.0f, 21.8f, -933.5f},
    {1, "Ammu-Nation", "Cypress Flats", 809.7f, 29.6f, -2159.1f},
    {1, "Ammu-Nation", "Sandy Shores", 1692.7f, 34.7f, 3761.4f},
    {1, "Ammu-Nation", "Paleto Bay", -331.2f, 31.5f, 6085.4f},
    {1, "Ammu-Nation", "Hawick", 253.6f, 69.9f, -51.0f},
    {1, "Ammu-Nation", "Pillbox Hill", 23.0f, 29.8f, -1105.7f},
    {1, "Ammu-Nation", "Tataviam Mountains", 2567.5f, 108.7f, 292.6f},
    {1, "Ammu-Nation", "Route 68", -1118.6f, 18.6f, 2700.1f},
    {1, "Ammu-Nation", "La Mesa", 841.9f, 28.2f, -1035.3f},
    {1, "Ammu-Nation", "Morningwood", -1304.2f, 36.7f, -395.1f},
    {1, "Ammu-Nation", "Chumash", -3173.3f, 20.8f, 1088.9f},
    {2, "LS Customs", "Burton", -365.4f, 37.9f, -131.8f},
    {2, "LS Customs", "Los Santos airport", -1155.5f, 13.7f, -2007.2f},
    {2, "LS Customs", "La Mesa", 731.8f, 22.7f, -1088.8f},
    {2, "LS Customs", "Route 68", 1175.0f, 38.3f, 2640.2f},
    {2, "Beeker's Garage", "Paleto Bay", 111.0f, 31.9f, 6626.4f},
    {3, "Clothes store", "Grapeseed", 1693.3f, 42.1f, 4823.5f},
    {3, "Clothes store", "Rockford Hills", -712.2f, 38.4f, -155.4f},
    {3, "Clothes store", "Del Perro", -1192.9f, 18.3f, -772.7f},
    {3, "Clothes store", "Textile City", 425.2f, 29.5f, -806.0f},
    {3, "Clothes store", "Burton", -162.7f, 39.7f, -303.4f},
    {3, "Clothes store", "Strawberry", 76.0f, 29.4f, -1392.9f},
    {3, "Clothes store", "Vespucci Canals", -822.2f, 11.3f, -1074.1f},
    {3, "Clothes store", "Morningwood", -1450.7f, 49.8f, -236.8f},
    {3, "Clothes store", "Paleto Bay", 4.3f, 31.9f, 6512.8f},
    {3, "Clothes store", "Harmony", 615.2f, 42.1f, 2762.9f},
    {3, "Clothes store", "Grand Senora Desert", 1196.8f, 38.2f, 2709.6f},
    {3, "Clothes store", "Chumash", -3171.5f, 20.9f, 1043.9f},
    {3, "Clothes store", "Route 68", -1101.0f, 19.1f, 2710.2f},
    {3, "Clothes store", "Vespucci Beach", -1207.7f, 5.4f, -1456.9f},
    {3, "Clothes store", "Hawick", 121.8f, 54.6f, -224.6f},
    {3, "Barber", "Rockford Hills", -814.3f, 37.6f, -183.8f},
    {3, "Barber", "Davis", 136.8f, 29.3f, -1708.4f},
    {3, "Barber", "Vespucci", -1282.6f, 7.0f, -1116.8f},
    {3, "Barber", "Sandy Shores", 1931.5f, 32.8f, 3729.7f},
    {3, "Barber", "Mirror Park", 1212.8f, 66.2f, -472.9f},
    {3, "Barber", "Hawick", -32.9f, 57.1f, -152.3f},
    {3, "Barber", "Paleto Bay", -278.1f, 31.7f, 6228.5f},
    {3, "Tattoo parlor", "El Burro Heights", 1322.6f, 52.2f, -1651.9f},
    {3, "Tattoo parlor", "Vespucci Beach", -1153.6f, 5.9f, -1425.6f},
    {3, "Tattoo parlor", "Downtown Vinewood", 322.1f, 104.5f, 180.4f},
    {3, "Tattoo parlor", "Chumash", -3170.0f, 21.8f, 1075.0f},
    {3, "Tattoo parlor", "Sandy Shores", 1864.6f, 34.0f, 3747.7f},
    {3, "Tattoo parlor", "Paleto Bay", -293.7f, 32.4f, 6200.0f},
    {4, "Hospital", "Strawberry", 307.7f, 29.9f, -1433.4f},
    {4, "Hospital", "Pillbox Hill", 357.4f, 28.8f, -593.4f},
    {4, "Hospital", "Rockford Hills", -449.7f, 34.5f, -340.8f},
    {4, "Hospital", "Sandy Shores", 1839.6f, 34.3f, 3672.9f},
    {4, "Hospital", "Paleto Bay", -247.8f, 32.4f, 6331.2f},
    {4, "Hospital", "El Burro Heights", 1151.2f, 35.4f, -1529.6f},
    {4, "Police station", "Mission Row", 425.1f, 30.7f, -979.5f},
    {4, "Police station", "Sandy Shores", 1853.2f, 34.3f, 3686.6f},
    {4, "Police station", "Paleto Bay", -446.1f, 31.7f, 6012.9f},
    {4, "Bolingbroke Penitentiary", "", 1845.9f, 45.7f, 2585.9f},
    {5, "Los Santos airport", "", -1034.6f, 13.8f, -2733.6f},
    {5, "Airport runway", "", -1336.0f, 13.9f, -3044.0f},
    {5, "Airport control tower roof", "", -982.7f, 89.5f, -2638.2f},
    {5, "Sandy Shores airfield", "", 1747.0f, 41.1f, 3273.7f},
    {5, "McKenzie airfield", "", 2121.7f, 41.1f, 4796.3f},
    {6, "Fort Zancudo", "", -2047.4f, 32.8f, 3132.1f},
    {5, "Del Perro Pier", "", -1850.1f, 13.0f, -1231.7f},
    {6, "Pier ferris wheel", "", -1670.7f, 13.0f, -1125.0f},
    {6, "Vespucci Beach", "", -1385.0f, 0.0f, -1530.0f},
    {5, "Paleto Bay pier", "", -275.5f, 7.4f, 6635.8f},
    {5, "Chumash pier", "", -3426.7f, 8.3f, 967.7f},
    {5, "Merryweather dock", "", 486.4f, 6.1f, -3339.7f},
    {5, "Cargo ship", "", 899.7f, 19.0f, -2882.2f},
    {5, "Elysian Island", "", 338.2f, 38.5f, -2715.9f},
    {5, "Jetsam terminal", "", 760.4f, 5.8f, -2943.2f},
    {6, "Maze Bank Tower roof", "", -75.0f, 326.2f, -818.2f},
    {6, "FIB building roof", "", 150.1f, 262.9f, -754.6f},
    {6, "IAA building roof", "", 134.1f, 262.9f, -637.9f},
    {6, "Legion Square", "", 195.2f, 0.0f, -933.8f},
    {6, "Pacific Standard Bank", "", 235.0f, 106.3f, 216.4f},
    {6, "Blaine County Savings Bank", "", -109.3f, 31.6f, 6464.0f},
    {6, "Maze Bank Arena roof", "", -324.3f, 67.0f, -1968.5f},
    {6, "Vinewood sign", "", 711.4f, 0.0f, 1198.1f},
    {6, "Vinewood Bowl", "", 686.2f, 130.5f, 578.0f},
    {6, "Galileo Observatory", "", -438.8f, 352.4f, 1076.1f},
    {6, "Kortz Center", "", -2243.8f, 174.6f, 264.0f},
    {7, "El Burro Heights oil fields", "", 1384.0f, 52.0f, -2057.1f},
    {4, "NOOSE headquarters", "", 2535.2f, 93.0f, -383.8f},
    {7, "Mount Chiliad", "", 450.7f, 806.2f, 5566.6f},
    {7, "Mount Gordo", "", 3059.6f, 197.1f, 5564.2f},
    {7, "God's Thumb", "", -1006.4f, 1.5f, 6272.4f},
    {7, "Northern tip", "", 24.8f, 19.1f, 7644.1f},
    {7, "Calafia train bridge", "", -517.9f, 89.8f, 4425.3f},
    {7, "Altruist camp", "", -1170.8f, 224.3f, 4926.6f},
    {7, "Hippy camp", "", 2476.7f, 41.2f, 3789.6f},
    {7, "Stab City", "", 127.0f, 46.8f, 3714.4f},
    {7, "Grapeseed", "", 1680.0f, 0.0f, 4800.0f},
    {7, "Chumash", "", -3192.6f, 20.2f, 1100.0f},
    {7, "Marlowe Vineyards", "", -1869.0f, 139.1f, 2095.7f},
    {7, "Weed farm", "", 2208.8f, 53.7f, 5578.2f},
    {7, "Humane Labs", "", 3618.5f, 28.7f, 3755.8f},
    {7, "Trevor's meth lab", "", 1391.8f, 39.0f, 3608.7f},
    {7, "Wind farm", "", 2354.0f, 101.1f, 1830.3f},
    {7, "Satellite dishes", "", 2062.1f, 47.4f, 2942.1f},
    {7, "Rebel Radio", "", 736.2f, 79.6f, 2583.1f},
    {7, "Power station chimney", "", 2732.9f, 83.7f, 1577.5f},
    {7, "Airplane graveyard", "", 2395.1f, 60.1f, 3049.6f},
    {7, "Quarry", "", 2954.2f, 41.0f, 2783.4f},
    {7, "Mineshaft", "", -595.3f, 131.4f, 2086.0f},
};

std::vector<Place> bl3All;
std::vector<std::string> s1Names;
std::vector<Place> s1Places;
std::vector<std::vector<Place>> bl3BySheet;

void BuildBl3() {
    if (!bl3All.empty()) return;
    int sc = 0;
    const Sheet* sheets = Sheets(Borderlands3, sc);
    bl3BySheet.assign(sc, {});
    for (const bl3map::Spot& s : bl3map::kSpots) {
        Place p{s.kind, s.name, s.note, s.u, 0.0f, s.v};
        bl3All.push_back(p);
        for (int i = 0; i < sc; ++i)
            if (std::strcmp(sheets[i].file, s.sheet) == 0) bl3BySheet[i].push_back(p);
    }
}

}

void SetPlaces(int game, const std::vector<LivePlace>& list) {
    if (game != ScheduleI) return;
    static const char* const notes[3] = {"A property you own.", "A property you can buy.", "A building you can go into."};
    s1Places.clear();
    s1Names.clear();
    s1Names.reserve(list.size());
    for (const LivePlace& p : list) s1Names.push_back(p.name);
    s1Places.reserve(list.size());
    for (size_t i = 0; i < list.size(); ++i) {
        int k = std::clamp(list[i].kind, 0, 2);
        s1Places.push_back({k, s1Names[i].c_str(), notes[k], list[i].x, list[i].y, list[i].z});
    }
}

const Place* SheetPlaces(int game, int sheet, int& count) {
    count = 0;
    if (game != Borderlands3) return nullptr;
    BuildBl3();
    if (sheet < 0 || sheet >= (int)bl3BySheet.size() || bl3BySheet[sheet].empty()) return nullptr;
    count = (int)bl3BySheet[sheet].size();
    return bl3BySheet[sheet].data();
}

const Place* Places(int game, int& count) {
    if (game == Subnautica) {
        count = (int)(sizeof(kSn1Places) / sizeof(kSn1Places[0]));
        return kSn1Places;
    }
    if (game == Subnautica2) {
        count = (int)(sizeof(kSn2Places) / sizeof(kSn2Places[0]));
        return kSn2Places;
    }
    if (game == SonsOfTheForest) {
        count = (int)(sizeof(kSotfPlaces) / sizeof(kSotfPlaces[0]));
        return kSotfPlaces;
    }
    if (game == Borderlands3) {
        BuildBl3();
        count = (int)bl3All.size();
        return bl3All.data();
    }
    if (game == GrandTheftAutoV) {
        count = (int)(sizeof(kGtavPlaces) / sizeof(kGtavPlaces[0]));
        return kGtavPlaces;
    }
    if (game == TheForest) {
        count = (int)(sizeof(kTfPlaces) / sizeof(kTfPlaces[0]));
        return kTfPlaces;
    }
    if (game == ScheduleI && !s1Places.empty()) {
        count = (int)s1Places.size();
        return s1Places.data();
    }
    count = 0;
    return nullptr;
}

const Area* Areas(int game, int& count) {
    if (game == Subnautica) {
        count = (int)(sizeof(kSn1Areas) / sizeof(kSn1Areas[0]));
        return kSn1Areas;
    }
    count = 0;
    return nullptr;
}

}
