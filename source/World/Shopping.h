#pragma once

#include "../Core/FileMgr.h"

enum ObjectPriceSection
{
    NoPrices,
    CarModsPrices,
    CarPaintJobPrices,
    FurniturePrices,
    ClothesPrices,
    HaircutPrices,
    TattoosPrices,
    GiftsPrices,
    FoodPrices,
    WeaponsPrices,
    PropertyPrices,
    NumberOfPrices,
};

class CShopping
{
    static int32 ms_priceSectionLoaded;
    static int32 ms_numPrices;

    struct ItemPrice
    {
        uint32 key;
        uint32 price;
        char nameTag[8];
    };

    static ItemPrice ms_prices[300];
    static char ms_shopLoaded[24];
    static int32 ms_numItemsInShop;
    static uint32 ms_shopContents[300];
    static const char* ms_sectionNames[];

public:
    static void LoadPrices(const char* pSectionName);
    static void LoadShop(const char* pShopName);
    static int32 GetPrice(uint32 key);
    static void Buy(uint32 key);
    static const char* GetNameTag(uint32 key);
    static int32 GetNumItemsInShop()
    {
        return ms_numItemsInShop;
    }
    static int32 GetItemInShop(int32 index)
    {
        return ms_shopContents[index];
    }
    static const char* GetShopLoaded()
    {
        return ms_shopLoaded;
    }
    static void RemoveLoadedShop();
    static void StoreVehicleMods();
    static void RestoreVehicleMods();

private:
    static void RemoveLoadedPrices();
    static int32 GetPriceSectionFromName(const char* pSectionName);
    static uint32 GetKey(const char* pTag, int32 section);
    static int32 FindItem(uint32 key);
    static bool FindSection(FILE* fid, const char* pSectionName);
    static bool FindSectionInSection(FILE* fid, const char* pParentSectionName, const char* pSectionName);
};
