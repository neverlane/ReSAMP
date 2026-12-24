#include "FxPrim.h"

#include <stdio.h>

rw::BlendFunction g_blendFunctions[FX_NUM_BLEND_FUNCTIONS] = {
    rw::BLENDZERO,      rw::BLENDONE,          rw::BLENDSRCCOLOR,  rw::BLENDINVSRCCOLOR,  rw::BLENDSRCALPHA,    rw::BLENDINVSRCALPHA,
    rw::BLENDDESTALPHA, rw::BLENDINVDESTALPHA, rw::BLENDDESTCOLOR, rw::BLENDINVDESTCOLOR, rw::BLENDSRCALPHASAT,
};

// a matrix entry stored as a signed 16-bit fraction
#define FX_DIV32767(x) ((x) / FX_MATRIX_SCALE)

FxPrimBP_c::FxPrimBP_c()
{
    m_texturePtr = NULL;
    m_texturePtr2 = NULL;
    m_texturePtr3 = NULL;
    m_texturePtr4 = NULL;
}

FxPrimBP_c::~FxPrimBP_c()
{
    if (m_texturePtr)
    {
        m_texturePtr->destroy();
        m_texturePtr = NULL;
    }

    if (m_texturePtr2)
    {
        m_texturePtr2->destroy();
        m_texturePtr2 = NULL;
    }

    if (m_texturePtr3)
    {
        m_texturePtr3->destroy();
        m_texturePtr3 = NULL;
    }

    if (m_texturePtr4)
    {
        m_texturePtr4->destroy();
        m_texturePtr4 = NULL;
    }
}

void FxPrimBP_c::GetRWMatrix(rw::Matrix* mat)
{
    if (m_matVals_i16 == NULL)
    {
        mat->right.x = 1.0f;
        mat->right.y = 0.0f;
        mat->right.z = 0.0f;
        mat->up.x = 0.0f;
        mat->up.y = 1.0f;
        mat->up.z = 0.0f;
        mat->at.x = 0.0f;
        mat->at.y = 0.0f;
        mat->at.z = 1.0f;
        mat->pos.x = 0.0f;
        mat->pos.y = 0.0f;
        mat->pos.z = 0.0f;
    }
    else
    {
        mat->right.x = FX_DIV32767(m_matVals_i16[0]);
        mat->right.y = FX_DIV32767(m_matVals_i16[1]);
        mat->right.z = FX_DIV32767(m_matVals_i16[2]);

        mat->up.x = FX_DIV32767(m_matVals_i16[3]);
        mat->up.y = FX_DIV32767(m_matVals_i16[4]);
        mat->up.z = FX_DIV32767(m_matVals_i16[5]);

        mat->at.x = FX_DIV32767(m_matVals_i16[6]);
        mat->at.y = FX_DIV32767(m_matVals_i16[7]);
        mat->at.z = FX_DIV32767(m_matVals_i16[8]);

        mat->pos.x = FX_DIV32767(m_matVals_i16[9]);
        mat->pos.y = FX_DIV32767(m_matVals_i16[10]);
        mat->pos.z = FX_DIV32767(m_matVals_i16[11]);
    }
}

FxPrim_c::FxPrim_c()
{
    m_bpPtr = NULL;
    m_fxSysPtr = NULL;
    m_enabled = true;
}

FxPrim_c::~FxPrim_c()
{
    m_bpPtr = NULL;
    m_fxSysPtr = NULL;
}

void FxPrim_c::Enable(bool on)
{
    m_enabled = on;
}
