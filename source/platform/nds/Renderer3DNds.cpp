/**
 * @file    Renderer3DNds.cpp
 * @brief   Nintendo DS (libnds GX) implementation of aegis::hal::Renderer3D.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "hal/Renderer3D.hpp"
#include "utils/MathUtils.hpp"

#include <nds.h>

namespace aegis::hal
{
namespace
{
int textureSizeToLibnds(uint16_t px)
{
    switch (px)
    {
    case 8:
        return TEXTURE_SIZE_8;
    case 16:
        return TEXTURE_SIZE_16;
    case 32:
        return TEXTURE_SIZE_32;
    case 64:
        return TEXTURE_SIZE_64;
    case 128:
        return TEXTURE_SIZE_128;
    case 256:
        return TEXTURE_SIZE_256;
    case 512:
        return TEXTURE_SIZE_512;
    case 1024:
        return TEXTURE_SIZE_1024;
    default:
        return TEXTURE_SIZE_64;
    }
}
} // namespace

void init3D(const View3DConfig& config)
{
    glInit();
    glEnable(config.settings);
    glClearColor(config.clearColor.red, config.clearColor.green, config.clearColor.blue, config.clearColor.alpha);
    glClearPolyID(config.clearPolyID);
    glClearDepth(config.clearDepth);
    glViewport(0, 0, 255, 191);

    constexpr ae::q20_12_t kDegreeModifier = ae::q20_12_t::from_raw_value(372827); // (1 << 15) / 360
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluPerspectivef32(static_cast<int>(config.fov * kDegreeModifier),
                      config.aspect.raw_value(),
                      config.nearPlane.raw_value(),
                      inttof32(config.farPlane));
    glPolyFmt(config.polyParams);

    if (config.outlineColor != -1)
    {
        glSetOutlineColor(0, static_cast<rgb>(config.outlineColor));
    }

    if (config.fogColor.red != -1)
    {
        glFogColor(config.fogColor.red, config.fogColor.green, config.fogColor.blue, config.fogColor.alpha);
        glFogShift(config.shift);
        glFogOffset(config.depth);
        uint8_t density = 0;
        for (uint8_t i = 0; i < 32; ++i)
        {
            glFogDensity(i, density);
            density = static_cast<uint8_t>(density + ((config.mass * i) >> 2));
            if (density > 127)
            {
                density = 127;
            }
        }
    }
}

void shutdown3D()
{
    glClearColor(0, 0, 0, 31);
    glClearDepth(0x7FFF);
    glFlush(0);
}

TextureHandle createTexture3D(uint16_t width, uint16_t height, const void* bitmap, bool isRGBA, bool wrapRepeat)
{
    if (bitmap == nullptr)
    {
        return -1;
    }
    int texId = -1;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    const int params = wrapRepeat ? (TEXGEN_TEXCOORD | GL_TEXTURE_WRAP_S | GL_TEXTURE_WRAP_T) : TEXGEN_TEXCOORD;
    const GL_TEXTURE_TYPE_ENUM fmt = isRGBA ? GL_RGBA : GL_RGB;
    DC_FlushRange(bitmap, static_cast<size_t>(width) * static_cast<size_t>(height) * sizeof(uint16_t));
    const int res =
        glTexImage2D(GL_TEXTURE_2D, 0, fmt, textureSizeToLibnds(width), textureSizeToLibnds(height), 0, params, bitmap);
    if (!res)
    {
        glDeleteTextures(1, &texId);
        return -1;
    }
    return texId;
}

void bindTexture3D(TextureHandle tex)
{
    if (tex < 0)
    {
        glBindTexture(0, 0);
        return;
    }
    glBindTexture(GL_TEXTURE_2D, tex);
}

void destroyTexture3D(TextureHandle tex)
{
    if (tex >= 0)
    {
        glDeleteTextures(1, &tex);
    }
}

DisplayListHandle registerDisplayList(const uint32_t* gxCommands)
{
    return reinterpret_cast<DisplayListHandle>(gxCommands);
}

void drawDisplayList(DisplayListHandle dl)
{
    if (dl != 0)
    {
        while (GFX_BUSY)
        {
        }
        glCallList(reinterpret_cast<const uint32_t*>(dl));
    }
}

void releaseDisplayList(DisplayListHandle)
{
}

void setCamera3D(const Vec3<ae::q20_12_t>& eye, const Vec3<ae::q20_12_t>& target, const Vec3<ae::q20_12_t>& up)
{
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    gluLookAtf32(eye.x.raw_value(),
                 eye.y.raw_value(),
                 eye.z.raw_value(),
                 target.x.raw_value(),
                 target.y.raw_value(),
                 target.z.raw_value(),
                 up.x.raw_value(),
                 up.y.raw_value(),
                 up.z.raw_value());
}

void pushMatrix3D()
{
    glPushMatrix();
}

void popMatrix3D()
{
    glPopMatrix(1);
}

void translate3D(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z)
{
    glTranslatef32(x.raw_value(), y.raw_value(), z.raw_value());
}

void translateRaw3D(int32_t rawX, int32_t rawY, int32_t rawZ)
{
    glTranslatef32(rawX, rawY, rawZ);
}

void rotateX3D(int16_t angle15)
{
    glRotateXi(angle15);
}

void rotateY3D(int16_t angle15)
{
    glRotateYi(angle15);
}

void rotateZ3D(int16_t angle15)
{
    glRotateZi(angle15);
}

void multMatrix3x3_3D(const int32_t m[9])
{
    m3x3 rotMatrix;
    for (int i = 0; i < 9; ++i)
    {
        rotMatrix.m[i] = m[i];
    }
    glMultMatrix3x3(&rotMatrix);
}

void scale3D(ae::q20_12_t factor)
{
    glScalef32(factor.raw_value(), factor.raw_value(), factor.raw_value());
}

void drawBillboard3D(ae::q4_12_t x,
                     ae::q4_12_t y,
                     ae::q4_12_t z,
                     ae::q4_12_t halfW,
                     ae::q4_12_t halfH,
                     ae::q12_4_t u0,
                     ae::q12_4_t v0,
                     ae::q12_4_t u1,
                     ae::q12_4_t v1,
                     TextureHandle tex,
                     bool faceCamera,
                     ae::q20_12_t eyeX,
                     ae::q20_12_t eyeZ)
{
    ae::q4_12_t rX{1};
    ae::q4_12_t rZ{0};

    if (faceCamera)
    {
        const ae::q20_12_t bx = ae::q20_12_t::from_raw_value(static_cast<int32_t>(x.raw_value()));
        const ae::q20_12_t bz = ae::q20_12_t::from_raw_value(static_cast<int32_t>(z.raw_value()));
        ae::q20_12_t dx = eyeX - bx;
        ae::q20_12_t dz = eyeZ - bz;
        const ae::q20_12_t dist = ae::math::length(dx, dz, ae::q20_12_t{0});
        if (dist > ae::q20_12_t{0.001})
        {
            dx = ae::math::div(dx, dist);
            dz = ae::math::div(dz, dist);
            rX = ae::q4_12_t::from_raw_value(static_cast<int16_t>(dz.raw_value()));
            rZ = ae::q4_12_t::from_raw_value(static_cast<int16_t>((-dx).raw_value()));
        }
    }

    const ae::q4_12_t rx = rX * halfW;
    const ae::q4_12_t rz = rZ * halfW;
    const ae::q4_12_t uy = halfH;

    if (tex >= 0)
    {
        glBindTexture(GL_TEXTURE_2D, tex);
    }
    glBegin(GL_QUADS);
    glTexCoord2t16(u0.raw_value(), v1.raw_value());
    glVertex3v16((x - rx).raw_value(), (y - uy).raw_value(), (z - rz).raw_value());
    glTexCoord2t16(u1.raw_value(), v1.raw_value());
    glVertex3v16((x + rx).raw_value(), (y - uy).raw_value(), (z + rz).raw_value());
    glTexCoord2t16(u1.raw_value(), v0.raw_value());
    glVertex3v16((x + rx).raw_value(), (y + uy).raw_value(), (z + rz).raw_value());
    glTexCoord2t16(u0.raw_value(), v0.raw_value());
    glVertex3v16((x - rx).raw_value(), (y + uy).raw_value(), (z - rz).raw_value());
    glEnd();
}

void flush3D()
{
    glFlush(0);
}

} // namespace aegis::hal
