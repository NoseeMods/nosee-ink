// Wardrobe categories of the game's own tattoos (1.0.2.1). Made by arac/dovme_kategorileri.py.
#pragma once
#include <cstdint>
constexpr uint32_t kTattooCats[] = {
    0x006fabe3, 0x012a53de, 0x04d172f6, 0x082cae2b, 0x089b9d09, 0x0c401bc2, 0x0d1f1b4d, 0x0d9b4bc4, 0x0fe62d1b, 0x12926679,
    0x13090c0c, 0x1509eaff, 0x1527e13c, 0x16af092e, 0x17c09418, 0x17cafac2, 0x18c93acd, 0x1f1e163b, 0x1f5890a9, 0x24235ca1,
    0x256a3a62, 0x25c3fbe2, 0x28286d14, 0x2b32474f, 0x2e3ff261, 0x2eedce35, 0x2efc9cdc, 0x302a6ad5, 0x375cd11a, 0x37ade687,
    0x399a9c28, 0x399fb475, 0x3a344dd0, 0x3e31b83c, 0x40520ccd, 0x413da039, 0x4214a25d, 0x42266c96, 0x44eb5200, 0x47a5d9db,
    0x4a151301, 0x4ac1b72a, 0x4c328051, 0x4f5cffdc, 0x509345d4, 0x50c96f0a, 0x51e00d73, 0x57989f8a, 0x5939ffe0, 0x5969339c,
    0x5c4adac3, 0x5cfb929b, 0x60b531c3, 0x63e686b7, 0x6594d21d, 0x65cdc12b, 0x66dfdb06, 0x67c224c3, 0x68a2bd50, 0x69057228,
    0x69dabb8b, 0x6b3970a2, 0x7054a1bb, 0x70c99fc5, 0x75eb5122, 0x764d8a26, 0x766ef65a, 0x78925e45, 0x7bb43cd5, 0x7fea21f5,
    0x8111acbd, 0x822a4d8c, 0x86cc072b, 0x8cf610fc, 0x8ec4f0aa, 0x9410e79c, 0x97d58b97, 0x980c20e1, 0x99ad9136, 0x9ab1c4de,
    0x9f28e232, 0xa34e73fa, 0xa4782c36, 0xa87a2e0f, 0xaa6996b4, 0xab86a011, 0xabb2213b, 0xad666f11, 0xaef4908b, 0xb0ea2a38,
    0xb249c93b, 0xb28d1f1a, 0xb3024c9f, 0xb3a919f8, 0xb9339a05, 0xb9aa0034, 0xba509595, 0xbba335b4, 0xbef4a1e0, 0xc671acaf,
    0xc7950f0f, 0xcdd20c03, 0xd069da5a, 0xd24982fd, 0xd37f7931, 0xd53acc89, 0xd5b7625f, 0xd5cf893b, 0xd75a045f, 0xd775abe6,
    0xdb2820cb, 0xdbd8d6c2, 0xe0bb7418, 0xe1251173, 0xe232c2d2, 0xe3a17fe7, 0xe534fd0f, 0xe85f0996, 0xe8e4417b, 0xe9e4a2eb,
    0xeb4099ee, 0xeb636bb7, 0xebd570e3, 0xec45046e, 0xed13b364, 0xf13cc158, 0xf1ba7686, 0xf3a56b84, 0xf4a6aca1, 0xf969c61b,
    0xfc7d53d9, 0xfcc0c531, 0xfd51ee81, 0xfd866d63, 0xfde1c3b3,
};
// Where on the body the ones are whose names are known.
constexpr struct { uint32_t category; const char* where; } kTattooPlaces[] = {
    {0x012a53de, "Right leg"}, // tattoolegsleevert
    {0x089b9d09, "Right arm"}, // tattooarmsleevert
    {0x0c401bc2, "Back"}, // tattoobacklwr
    {0x0d1f1b4d, "Back"}, // tattoobackfull
    {0x0d9b4bc4, "Back"}, // tattoobackctr
    {0x0fe62d1b, "Right collarbone"}, // tattoocollarrt
    {0x12926679, "Neck"}, // tattooneckctr
    {0x13090c0c, "Back"}, // tattoobackupr
    {0x1509eaff, "Left hand"}, // tattoohandlt
    {0x16af092e, "Left chest"}, // tattoochestlt
    {0x17cafac2, "Right hip"}, // tattoohiprt
    {0x1f1e163b, "Left stomach"}, // tattoostomachlt
    {0x1f5890a9, "Left hip"}, // tattoohiplt
    {0x25c3fbe2, "Back"}, // tattoobacklwrctr
    {0x28286d14, "Chest"}, // tattoochestctr
    {0x2b32474f, "Back"}, // tattoobackmid
    {0x2e3ff261, "Left arm"}, // tattooarmsleevelt
    {0x2efc9cdc, "Left back"}, // tattoobackuprlt
    {0x302a6ad5, "Right ribs"}, // tattooribsrt
    {0x399a9c28, "Stomach"}, // tattoostomach
    {0x399fb475, "Right neck"}, // tattooneckrt
    {0x3e31b83c, "Collarbone"}, // tattoocollarctr
    {0x413da039, "Left calf"}, // tattooleglwrlt
    {0x42266c96, "Collarbone"}, // tattoocollarfull
    {0x44eb5200, "Left neck"}, // tattoonecklt
    {0x509345d4, "Right calf"}, // tattooleglwrrt
    {0x5969339c, "Left collarbone"}, // tattoocollarlt
    {0x5cfb929b, "Stomach"}, // tattoostomachctr
    {0x66dfdb06, "Left thigh"}, // tattooleguprlt
    {0x68a2bd50, "Right chest"}, // tattoochestrt
    {0x69057228, "Left forearm"}, // tattooarmlwrlt
    {0x69dabb8b, "Chest"}, // tattoochestfull
    {0x6b3970a2, "Left upper arm"}, // tattooarmuprrtlt
    {0x7054a1bb, "Right back"}, // tattoobackuprrt
    {0x75eb5122, "Left leg"}, // tattoolegsleevelt
    {0x766ef65a, "Upper torso"}, // tattoobodyupr
    {0x78925e45, "Left back"}, // tattoobackmidlt
    {0x7bb43cd5, "Right temple"}, // tattoofacetemplert
    {0x7fea21f5, "Right forearm"}, // tattooarmlwrrt
    {0x822a4d8c, "Left shoulder"}, // tattooarmshoulderlt
    {0x8ec4f0aa, "Left back"}, // tattoobacklt
    {0x97d58b97, "Left wrist"}, // tattoowristlt
    {0x980c20e1, "Back"}, // tattoobackuprctr
    {0x9ab1c4de, "Left upper arm"}, // tattooarmuprlt
    {0x9f28e232, "Right hip"}, // tattoobuttrt
    {0xa34e73fa, "Right brow"}, // tattoofacebrowrt
    {0xa87a2e0f, "Left ribs"}, // tattooribslt
    {0xabb2213b, "Left elbow"}, // tattooarmelbowlt
    {0xb249c93b, "Right shoulder"}, // tattooarmshoulderrt
    {0xb28d1f1a, "Right hand"}, // tattoohandrt
    {0xb3024c9f, "Right wrist"}, // tattoowristrt
    {0xb9aa0034, "Right foot"}, // tattoofeetrt
    {0xc7950f0f, "Left torso"}, // tattootorsolt
    {0xcdd20c03, "Right torso"}, // tattootorsofrt
    {0xd24982fd, "Neck"}, // tattooneckbck
    {0xd37f7931, "Torso"}, // tattootorsoctr
    {0xd53acc89, "Left thigh"}, // tattooleguprrtlt
    {0xd5b7625f, "Left knee"}, // tattoolegkneelt
    {0xd5cf893b, "Right torso"}, // tattootorsort
    {0xdb2820cb, "Right back"}, // tattoobackmidrt
    {0xe85f0996, "Right back"}, // tattoobackrt
    {0xe9e4a2eb, "Torso"}, // tattootorsofull
    {0xeb4099ee, "Head"}, // tattooheadfull
    {0xec45046e, "Left brow"}, // tattoofacebrowlt
    {0xed13b364, "Right thigh"}, // tattooleguprrt
    {0xf13cc158, "Left foot"}, // tattoofeetlt
    {0xf1ba7686, "Neck"}, // tattooneckfull
    {0xf3a56b84, "Right upper arm"}, // tattooarmuprrt
    {0xf4a6aca1, "Right knee"}, // tattoolegkneert
    {0xf969c61b, "Right forehead"}, // tattoofaceforeheadrt
    {0xfd51ee81, "Right elbow"}, // tattooarmelbowrt
    {0xfde1c3b3, "Right stomach"}, // tattoostomachrt
};
