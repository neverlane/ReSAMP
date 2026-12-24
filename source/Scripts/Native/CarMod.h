// carmod1.txt (CARMOD): the Transfender, Loco Low Co. and Wheel Arch Angels mod garages
#pragma once

#include "../../Core/Maths/Vector.h"

class CVehicle;

// the events of sa-mp's opcode 09c6, which its carmod1 raises at every point the shop changes the car
enum eCarModEvent
{
    CARMOD_EVENT_PAINTJOB = 1, // param1: the paintjob, -1 for none
    CARMOD_EVENT_COMPONENT,    // param1: the upgrade model bought
    CARMOD_EVENT_COLOURS,      // param1, param2: the car's two colours
    CARMOD_EVENT_SHOP,         // param1: 1 entering the shop, 0 leaving; param2: the shop's area
};

typedef void (*CarModEventHandler)(eCarModEvent Event, CVehicle* pVehicle, int32 Param1, int32 Param2);

// the vehicle mod slots
enum
{
    VEHICLE_UPGRADE_BONNET,
    VEHICLE_UPGRADE_BONNET_LEFT_RIGHT,
    VEHICLE_UPGRADE_SPOILER,
    VEHICLE_UPGRADE_WING,
    VEHICLE_UPGRADE_FRONT_BULLBAR,
    VEHICLE_UPGRADE_REAR_BULLBAR,
    VEHICLE_UPGRADE_FRONT_LIGHTS,
    VEHICLE_UPGRADE_ROOF,
    VEHICLE_UPGRADE_NITRO,
    VEHICLE_UPGRADE_HYDRAULICS,
    VEHICLE_UPGRADE_STEREO,
    VEHICLE_REPLACEMENT_CHASSIS,
    VEHICLE_REPLACEMENT_WHEEL,
    VEHICLE_REPLACEMENT_EXHAUST,
    VEHICLE_REPLACEMENT_FRONT_BUMPER,
    VEHICLE_REPLACEMENT_REAR_BUMPER,
    VEHICLE_REPLACEMENT_MISC,
};

class CCarMod
{
    enum
    {
        NUM_MENU_ITEMS = 12,
        NUM_MOD_TYPES = 17,
        NUM_CAMERAS = 15,
        // the main menu's pseudo types for paintjobs and colours
        TYPE_PAINTJOB = 100,
        TYPE_COLOUR = 101,
    };

    // the script's 10082 and 10083
    int m_Stage;
    int m_Step;
    // 10431, refetched every frame as the script does
    CVehicle* m_pCar;
    // 10428-10430 and which garage (10483-10485), for putting the car back outside
    CVector m_ExitPos;
    int m_Garage;
    // 10448
    int m_DoorLockState;
    // 10482 and 10486
    int32 m_CarModelAtEntry;
    int32 m_CarModel;
    // 10416, 2544, 2545 and 10417: each refusal is printed once
    bool m_bRefusalShown;
    bool m_bNoMoneyShown;
    bool m_bAlreadyOwnedShown;
    bool m_bSameColourShown;
    // 32@
    uint32 m_TimerStart;
    // 154
    int m_Language;

    // 10088-10177, each camera a position and a point to look at, and 10181-10186 the preview camera
    CVector m_Cams[NUM_CAMERAS][2];
    CVector m_PreviewCam[2];

    // the menus: 2419 (main), 2423 (items), 10426 (colour grid), 10424 (buy box), 10436 (colour slot) and their flags
    uint8 m_MainMenu, m_ItemMenu, m_GridMenu, m_BuyMenu, m_SlotMenu;
    bool m_bMainMenu, m_bItemMenu, m_bGridMenu, m_bBuyMenu, m_bSlotMenu;
    // 11564, the last menu made
    int m_LastMenuType;

    // 2450, 2426, 2438 and 2498: the shown items' labels, prices, upgrade models and whether they can be bought
    char m_Labels[NUM_MENU_ITEMS][9];
    int32 m_Prices[NUM_MENU_ITEMS];
    int32 m_ItemModels[NUM_MENU_ITEMS];
    bool m_ItemActive[NUM_MENU_ITEMS];
    // 10399: the main menu's mod types
    int32 m_MenuTypes[NUM_MENU_ITEMS];
    // 10187
    int m_NumMainItems;
    // 10207-10398 and their counts 10190-10206: the shop's upgrades by mod type
    int32 m_TypeItems[NUM_MOD_TYPES][NUM_MENU_ITEMS];
    int m_TypeCount[NUM_MOD_TYPES];
    // 2514
    int32 m_NumItemsInShop;
    // 10413 and 10414
    int m_NumItems;
    int m_NumItemsToActivate;
    // 10481
    int m_NumAvailableMods;

    // 10411, 10412, 10438 and 10440
    int m_SelMain;
    int m_SelItem;
    int m_SelSlot;
    int m_SelColour;
    // 10441 and 10442
    bool m_bSlot1;
    // 10443
    int m_NumColourSlots;
    // 10084 and 10446
    int32 m_NumColours;
    int32 m_NumPaintjobs;

    // 10422, 10423 and 10085: the car as bought
    int32 m_Colour1;
    int32 m_Colour2;
    int32 m_Paintjob;
    // 10086 and 10087: the previewed paintjob and its 1-based number
    int32 m_NewPaintjob;
    int32 m_PaintjobNumber;
    // 10415 and 10421: the previewed upgrade and what the car has in its slot
    int32 m_ModModel;
    int32 m_CurrentMod;

    bool DetectGarage(int Garage, CPed* pPlayerPed);
    void EnterGarage(int Garage);
    void SetUpCameras();

    void DeleteMenusOnFoot();
    void CountAvailableMods();
    void BuildMainMenu();
    void BuildItemList();
    void PadItemList(int From);
    void FindNumColourSlots();
    void CreateMainMenu();
    void CreateItemMenu();
    void CreateColourGrid();
    void CreateColourSlotMenu();
    void CreateBuyMenu();
    void DeleteShopMenus();
    void BackToMainMenu();
    void CleanUp();

    int MenuY(int Language1Y, int OtherY) const;
    void SetCamera(const CVector* pCam);
    void Buy();

public:
    // sa-mp's network layer hooks this: every change the shop makes to the car goes through CommitEvent
    static CarModEventHandler ms_EventHandler;
    static void CommitEvent(eCarModEvent Event, CVehicle* pVehicle, int32 Param1, int32 Param2);

    // main.scm's trigger: starts the brain while a mod garage is open, then ticks it
    static void Update();
    static void Shutdown();

    CCarMod();
    ~CCarMod();
    bool Process();
};
