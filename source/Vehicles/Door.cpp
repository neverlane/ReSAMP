#include "Door.h"

#include "../Core/General.h"
#include "../Core/Maths/Maths.h"
#include "../Core/Maths/Matrix.h"
#include "../Core/Timer.h"
#include "../ModelInfo/ModelIds.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../World/Camera/Camera.h"
#include "Automobile.h"
#include "Vehicle.h"

float CDoor::DOOR_SPEED_MAX_CAPPED = 0.5f;
float CBouncingPanel::BOUNCE_SPRING_DAMP_MULT = 0.95f;
float CBouncingPanel::BOUNCE_SPRING_RETURN_MULT = 0.1f;
float CBouncingPanel::BOUNCE_VEL_CHANGE_LIMIT = 0.1f;
float CBouncingPanel::BOUNCE_HANGING_DAMP_MULT = 0.98f;
float CBouncingPanel::BOUNCE_HANGING_RETURN_MULT = 0.02f;

static const float DOOR_SPEED_MIN_LIMIT = 0.001f;
static const float DOOR_SPEED_MIN_LIMIT_TRAIN = 0.002f;
static const float DOOR_DAMP_RATE = 0.97f;
static const float DOOR_DAMP_RATE_BOAT = 0.98f;
static const float DOOR_DAMP_RATE_FIRETRUCK = 0.92f;
static const float DOOR_DAMP_RATE_BONNET = 0.97f;
static const float DOOR_DAMP_RATE_CHASSIS = 0.98f;
static const float DOOR_DAMP_RATE_CHASSIS_CUTSCENE = 0.95f;
static const float DOOR_SPRING_RATE_CHASSIS = 0.06f;
static const float DOOR_APPLY_RATE_CHASSIS = 0.025f;
static const float DOOR_APPLY_RATE_CHASSIS_CUTSCENE = 0.0f;
static const float DOOR_SPEED_MAX_CAPPED_CHASSIS = 0.02f;
static const float DOOR_SPEED_MAX_CAPPED_FIRETRUCK = 0.05f;
static const float DOOR_SPRING_RATE_FIRETRUCK = 0.01f;
static const float DOOR_SLAM_SHUT_SPEED = 0.1f;

bool CDoor::Process(CVehicle* pVehicle, CVector& vecOldMoveSpeed, CVector& vecOldTurnSpeed, CVector& vecOffset)
{
    CVector vecVelocity = pVehicle->GetSpeed(vecOffset);
    CVector vecOldVelocity = CrossProduct(vecOldTurnSpeed, vecOffset) + vecOldMoveSpeed;

    CVector vecAcceleration = vecVelocity - vecOldVelocity;
    if (m_nDirn & DOOR_FLAG_BONNET)
        vecAcceleration.z += CTimer::GetTimeStep() * (PHYSICAL_GRAVITY * 0.2f);
    else
        vecAcceleration.z += CTimer::GetTimeStep() * PHYSICAL_GRAVITY;

    CMatrix mat(pVehicle->GetMatrix());
    vecAcceleration = Multiply3x3(vecAcceleration, mat);

    CVector vecDirn(0.0f, 0.0f, 0.0f);
    uint8 nDirn = m_nDirn & DOOR_DIRN_MASK;
    switch (nDirn)
    {
        case DOOR_DIRN_POS_X:
            vecDirn.x = 1.0f;
            break;
        case DOOR_DIRN_NEG_X:
            vecDirn.x = -1.0f;
            break;
        case DOOR_DIRN_POS_Y:
            vecDirn.y = 1.0f;
            break;
        case DOOR_DIRN_NEG_Y:
            vecDirn.y = -1.0f;
            break;
        case DOOR_DIRN_POS_Z:
            vecDirn.z = 1.0f;
            break;
        case DOOR_DIRN_NEG_Z:
            vecDirn.z = -1.0f;
            break;
    }

    float fSin = CMaths::Sin(m_fAngle);
    float fCos = CMaths::Cos(m_fAngle);
    float fAngVel = 0.0f;

    switch (m_nAxis)
    {
        case DOOR_AXIS_Z:
            vecDirn = CVector(fCos * vecDirn.x - fSin * vecDirn.y, fSin * vecDirn.x + fCos * vecDirn.y, vecDirn.z);
            fAngVel = CrossProduct(vecAcceleration, vecDirn).z;
            break;
        case DOOR_AXIS_X:
            vecDirn = CVector(vecDirn.x, fCos * vecDirn.y - fSin * vecDirn.z, fSin * vecDirn.y + fCos * vecDirn.z);
            fAngVel = CrossProduct(vecAcceleration, vecDirn).x;
            break;
        case DOOR_AXIS_Y:
            vecDirn = CVector(fCos * vecDirn.x + fSin * vecDirn.z, vecDirn.y, fCos * vecDirn.z - fSin * vecDirn.x);
            fAngVel = CrossProduct(vecAcceleration, vecDirn).y;
            break;
    }

    if (m_nDirn & DOOR_FLAG_SPRING)
    {
        if (TheCamera.m_WideScreenOn || (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pVehicle)->nNoOfContactWheels == 0))
            m_fAngVel = (fAngVel * DOOR_APPLY_RATE_CHASSIS_CUTSCENE) + m_fAngVel;
        else
            m_fAngVel = (fAngVel * DOOR_APPLY_RATE_CHASSIS) + m_fAngVel;
    }
    else
    {
        if (CMaths::Abs(fAngVel) > DOOR_SPEED_MIN_LIMIT || CMaths::Abs(m_fAngVel) > DOOR_SPEED_MIN_LIMIT)
            m_fAngVel += fAngVel;
    }

    if (m_nDirn & DOOR_FLAG_SPRING)
    {
        float fRate = DOOR_DAMP_RATE_CHASSIS;
        if (TheCamera.m_WideScreenOn || (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR && ((CAutomobile*)pVehicle)->nNoOfContactWheels == 0))
            fRate = DOOR_DAMP_RATE_CHASSIS_CUTSCENE;
        m_fAngVel *= CMaths::Pow(fRate, CTimer::GetTimeStep());
        m_fAngVel -= m_fAngle * DOOR_SPRING_RATE_CHASSIS * CTimer::GetTimeStep();
    }
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BOAT)
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE_BOAT, CTimer::GetTimeStepRatio30());
    else if (pVehicle->GetModelIndex() == MODEL_FIRELA)
    {
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE_FIRETRUCK, CTimer::GetTimeStepRatio30());
        m_fAngVel -= m_fAngle * DOOR_SPRING_RATE_FIRETRUCK * CTimer::GetTimeStep();
    }
    else if (m_nDirn & DOOR_FLAG_BONNET)
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE_BONNET, CTimer::GetTimeStepRatio30());
    else
        m_fAngVel *= CMaths::Pow(DOOR_DAMP_RATE, CTimer::GetTimeStepRatio30());

    float fCapSpeed = DOOR_SPEED_MAX_CAPPED;
    if (m_nDirn & DOOR_FLAG_SPRING)
        fCapSpeed = DOOR_SPEED_MAX_CAPPED_CHASSIS;
    else if (m_nDirn & DOOR_FLAG_SLOW)
        fCapSpeed = DOOR_SPEED_MAX_CAPPED_FIRETRUCK;

    if (m_fAngVel > fCapSpeed)
        m_fAngVel = fCapSpeed;
    else if (m_fAngVel < -fCapSpeed)
        m_fAngVel = -fCapSpeed;

    // the speed is per 30 fps frame
    float fAngle = m_fAngle + m_fAngVel * CTimer::GetTimeStepRatio30();
    m_fAngle = fAngle;

    if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
        m_nDoorState = DOOR_STATE_SWINGING;

    bool bPosOpenRotation = !(m_fOpenAngle < m_fClosedAngle);

    if ((bPosOpenRotation && fAngle > m_fOpenAngle) || (!bPosOpenRotation && fAngle < m_fOpenAngle))
    {
        m_fAngle = m_fOpenAngle;
        m_fAngVel *= DOOR_HIT_OPEN_BOUNCE;
        if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
            m_nDoorState = DOOR_STATE_HIT_OPEN;
    }
    else if ((bPosOpenRotation && fAngle < m_fClosedAngle) || (!bPosOpenRotation && fAngle > m_fClosedAngle))
    {
        m_fAngle = m_fClosedAngle;
        if ((m_nDirn & DOOR_FLAG_LATCHES) && !(m_nDirn & DOOR_FLAG_KEEP_STATE) && CMaths::Abs(m_fAngVel) > DOOR_SLAM_SHUT_SPEED)
        {
            m_fAngVel = 0.0f;
            m_nDoorState = DOOR_STATE_SLAMMED_SHUT;
            return true;
        }
        else
        {
            if (m_nDirn & DOOR_FLAG_BONNET)
                m_fAngVel *= DOOR_BONNET_HIT_CLOSED_BOUNCE;
            else
                m_fAngVel *= DOOR_HIT_CLOSED_BOUNCE;
            if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
                m_nDoorState = DOOR_STATE_HIT_CLOSED;
        }
    }

    return false;
}

bool CDoor::ProcessImpact(CVehicle* pVehicle, CVector& vecOldMoveSpeed, CVector& vecOldTurnSpeed, CVector& vecOffset)
{
    CVector vecVelocity = pVehicle->GetSpeed(vecOffset);
    CVector vecOldVelocity = CrossProduct(vecOldTurnSpeed, vecOffset) + vecOldMoveSpeed;

    CVector vecAcceleration = vecVelocity - vecOldVelocity;

    CMatrix mat(pVehicle->GetMatrix());

    CVector vecDirection;
    uint8 nDirn = m_nDirn & DOOR_DIRN_MASK;
    switch (nDirn)
    {
        case DOOR_DIRN_POS_X:
            vecDirection = pVehicle->GetMatrix().GetRight();
            break;
        case DOOR_DIRN_NEG_X:
            vecDirection = -pVehicle->GetMatrix().GetRight();
            break;
        case DOOR_DIRN_POS_Y:
            vecDirection = pVehicle->GetMatrix().GetForward();
            break;
        case DOOR_DIRN_NEG_Y:
            vecDirection = -pVehicle->GetMatrix().GetForward();
            break;
        case DOOR_DIRN_POS_Z:
            vecDirection = pVehicle->GetMatrix().GetUp();
            break;
        case DOOR_DIRN_NEG_Z:
            vecDirection = -pVehicle->GetMatrix().GetUp();
            break;
    }

    float fAngVel = 0.0f;
    switch (m_nAxis)
    {
        case DOOR_AXIS_Z:
            fAngVel = CrossProduct(vecAcceleration, vecDirection).z;
            break;
        case DOOR_AXIS_X:
            fAngVel = CrossProduct(vecAcceleration, vecDirection).x;
            break;
        case DOOR_AXIS_Y:
            fAngVel = CrossProduct(vecAcceleration, vecDirection).y;
            break;
    }

    static const float POP_OPEN_DOOR_ACCEL_LIMIT = 0.1f;
    float fLimit = CGeneral::GetRandomNumberInRange(0.75f, 1.5f) * POP_OPEN_DOOR_ACCEL_LIMIT;

    bool bPosOpenRotation = !(m_fOpenAngle < m_fClosedAngle);

    if (bPosOpenRotation && fAngVel > fLimit)
        return true;
    else if (!bPosOpenRotation && fAngVel < -fLimit)
        return true;

    return false;
}

void CDoor::Open(float fAngRatio)
{
    m_fPrevAngle = m_fAngle;

    if (fAngRatio < 1.0f)
    {
        m_fAngle = m_fOpenAngle * fAngRatio;
        if (m_fAngle == 0.0f)
            m_fAngVel = 0.0f;
    }
    else
    {
        m_fAngle = m_fOpenAngle;
        if (!(m_nDirn & DOOR_FLAG_KEEP_STATE))
            m_nDoorState = DOOR_STATE_HIT_OPEN;
    }
}

float CDoor::GetAngleOpenRatio() const
{
    if (RetAngleWhenOpen() != 0.0f)
        return RetDoorAngle() / RetAngleWhenOpen();

    return 0.0f;
}

bool CDoor::IsClosed() const
{
    if (RetDoorAngle() == RetAngleWhenClosed())
        return true;

    return false;
}

bool CDoor::IsFullyOpen() const
{
    if (CMaths::Abs(RetDoorAngle()) >= CMaths::Abs(RetAngleWhenOpen()) - 0.5)
        return true;

    return false;
}

bool CTrainDoor::IsClosed() const
{
    if (RetDoorTrans() == RetTranslationWhenClosed())
        return true;

    return false;
}

bool CTrainDoor::IsFullyOpen() const
{
    if (CMaths::Abs(RetDoorTrans()) >= CMaths::Abs(RetTranslationWhenOpen()) - 0.5)
        return true;

    return false;
}

float CTrainDoor::RetTranslationWhenClosed() const
{
    if (CMaths::Abs(fMinTrans) > CMaths::Abs(fMaxTrans))
        return fMaxTrans;

    return fMinTrans;
}

float CTrainDoor::RetTranslationWhenOpen() const
{
    if (CMaths::Abs(fMinTrans) > CMaths::Abs(fMaxTrans))
        return fMinTrans;

    return fMaxTrans;
}

void CTrainDoor::Open(float fRatio)
{
    float fTransWhenFullyOpen;

    if (CMaths::Abs(fMinTrans) > CMaths::Abs(fMaxTrans))
        fTransWhenFullyOpen = fMinTrans;
    else
        fTransWhenFullyOpen = fMaxTrans;

    if (fRatio < 1.0f)
        m_fTrans = fTransWhenFullyOpen * fRatio;
    else
    {
        m_nDoorState = DOOR_STATE_HIT_OPEN;
        m_fTrans = fTransWhenFullyOpen;
    }
}

void CBouncingPanel::SetPanel(int16 nIndex, int16 nAxis, float fMult)
{
    m_nComponentIndex = nIndex;
    m_nBounceAxis = nAxis;
    m_fBounceApplyMult = fMult;

    m_vecBounceAngle = CVector(0.0f, 0.0f, 0.0f);
    m_vecBounceTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
}

void CBouncingPanel::ProcessPanel(CVehicle* pVehicle, rw::Frame* pNode, CVector vecOldMoveSpeed, CVector vecOldTurnSpeed, float fReturnMult, float fDampMult)
{
    CMatrix matrix((&pNode->matrix), false);
    CVector vecOffset = Multiply3x3(pVehicle->GetMatrix(), matrix.GetTranslate());

    CVector vecVelocity = pVehicle->GetSpeed(vecOffset);
    CVector vecOldVelocity = CrossProduct(vecOldTurnSpeed, vecOffset) + vecOldMoveSpeed;
    CVector vecAccel = vecVelocity - vecOldVelocity;
    vecAccel = Multiply3x3(vecAccel, pVehicle->GetMatrix());

    float fLimit;

    if (m_nBounceAxis == 0)
    {
        fLimit = m_fBounceApplyMult * MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.z));
        m_vecBounceTurnSpeed.y += fLimit;
        fLimit = m_fBounceApplyMult * MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.y));
        m_vecBounceTurnSpeed.z += fLimit;
    }
    else if (m_nBounceAxis == 1)
    {
        fLimit = m_fBounceApplyMult * MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.z));
        m_vecBounceTurnSpeed.x += fLimit;
        fLimit = m_fBounceApplyMult * MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.y));
        m_vecBounceTurnSpeed.z += fLimit;
    }
    else if (m_nBounceAxis == 2)
    {
        fLimit = m_fBounceApplyMult * MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.y));
        m_vecBounceTurnSpeed.x += fLimit;
        fLimit = m_fBounceApplyMult * MIN(BOUNCE_VEL_CHANGE_LIMIT, MAX(-BOUNCE_VEL_CHANGE_LIMIT, vecAccel.x));
        m_vecBounceTurnSpeed.y += fLimit;
    }

    if (fReturnMult > -1.0f && fDampMult > -1.0f)
    {
        m_vecBounceTurnSpeed -= m_vecBounceAngle * fReturnMult * CTimer::GetTimeStep();
        m_vecBounceTurnSpeed *= CMaths::Pow(fDampMult, CTimer::GetTimeStep());
    }
    else if (m_nBounceAxis == 2)
    {
        m_vecBounceTurnSpeed -= BOUNCE_HANGING_RETURN_MULT * m_vecBounceAngle * CTimer::GetTimeStep();
        m_vecBounceTurnSpeed *= CMaths::Pow(BOUNCE_HANGING_DAMP_MULT, CTimer::GetTimeStep());
    }
    else
    {
        m_vecBounceTurnSpeed -= BOUNCE_SPRING_RETURN_MULT * m_vecBounceAngle * CTimer::GetTimeStep();
        m_vecBounceTurnSpeed *= CMaths::Pow(BOUNCE_SPRING_DAMP_MULT, CTimer::GetTimeStep());
    }

    m_vecBounceAngle += m_vecBounceTurnSpeed * CTimer::GetTimeStep();

    if (m_nBounceAxis == 0)
    {
        matrix.yx = m_vecBounceAngle.z;
        matrix.zx = m_vecBounceAngle.y;
    }
    else if (m_nBounceAxis == 1)
    {
        matrix.xy = m_vecBounceAngle.z;
        matrix.zy = m_vecBounceAngle.x;
    }
    else if (m_nBounceAxis == 2)
    {
        matrix.yz = m_vecBounceAngle.x;
        matrix.xz = m_vecBounceAngle.y;
    }

    matrix.UpdateRW();
}
