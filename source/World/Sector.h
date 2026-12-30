#pragma once

#include "../Core/Templates/PtrList.h"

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
