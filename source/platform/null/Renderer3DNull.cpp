/**
 * @file    Renderer3DNull.cpp
 * @brief   Headless host-test implementation of aegis::hal::Renderer3D.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Renderer3D.hpp"

namespace aegis::hal
{
namespace
{
int gNextTextureId = 1;
} // namespace

void init3D(const View3DConfig&)
{
}

void shutdown3D()
{
    gNextTextureId = 1;
}

TextureHandle createTexture3D(uint16_t, uint16_t, const void* bitmap, bool, bool)
{
    return (bitmap != nullptr) ? gNextTextureId++ : -1;
}

void bindTexture3D(TextureHandle)
{
}

void destroyTexture3D(TextureHandle)
{
}

DisplayListHandle registerDisplayList(const uint32_t* gxCommands)
{
    return reinterpret_cast<DisplayListHandle>(gxCommands);
}

void drawDisplayList(DisplayListHandle)
{
}

void releaseDisplayList(DisplayListHandle)
{
}

void setCamera3D(const Vec3<ae::q20_12_t>&, const Vec3<ae::q20_12_t>&, const Vec3<ae::q20_12_t>&)
{
}

void pushMatrix3D()
{
}

void popMatrix3D()
{
}

void translate3D(ae::q20_12_t, ae::q20_12_t, ae::q20_12_t)
{
}

void translateRaw3D(int32_t, int32_t, int32_t)
{
}

void rotateX3D(int16_t)
{
}

void rotateY3D(int16_t)
{
}

void rotateZ3D(int16_t)
{
}

void scale3D(ae::q20_12_t)
{
}

int16_t degreesToAngle15(int degrees)
{
    return static_cast<int16_t>((degrees * 32768) / 360);
}

void setPolyFormat3D(uint32_t)
{
}

void drawBillboard3D(ae::q4_12_t,
                     ae::q4_12_t,
                     ae::q4_12_t,
                     ae::q4_12_t,
                     ae::q4_12_t,
                     ae::q12_4_t,
                     ae::q12_4_t,
                     ae::q12_4_t,
                     ae::q12_4_t,
                     TextureHandle,
                     bool,
                     ae::q20_12_t,
                     ae::q20_12_t)
{
}

void flush3D()
{
}

} // namespace aegis::hal
