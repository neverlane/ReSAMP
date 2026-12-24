#pragma once

#include "../Core/Templates/PtrList.h"

// CWorld::ms_aSectors is 120 x 120 of them
class CSector
{
protected:
    CPtrListSingleLink m_buildingPtrListArray;
    CPtrListDoubleLink m_dummyPtrListArray;

public:
    CPtrListSingleLink& GetOverlapBuildingPtrList()
    {
        return m_buildingPtrListArray;
    }
    CPtrListDoubleLink& GetOverlapDummyPtrList()
    {
        return m_dummyPtrListArray;
    }
};

// CWorld::ms_aRepeatSectors is 16 x 16 of them
class CRepeatSector
{
protected:
    CPtrListDoubleLink m_ptrListArray[3];

public:
    CPtrListDoubleLink& GetOverlapVehiclePtrList()
    {
        return m_ptrListArray[0];
    }
    CPtrListDoubleLink& GetOverlapPedPtrList()
    {
        return m_ptrListArray[1];
    }
    CPtrListDoubleLink& GetOverlapObjectPtrList()
    {
        return m_ptrListArray[2];
    }
};
