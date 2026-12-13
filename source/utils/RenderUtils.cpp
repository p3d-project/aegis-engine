/**
 * @file    RenderUtils.cpp
 * @brief   Implements portable 2D/3D rendering helpers delegating to aegis::hal.
 * @author  Gregory Munro (ggmini)
 */

#include "RenderUtils.hpp"
#include "hal/Display2D.hpp"
#include "hal/Renderer3D.hpp"
#include <bit>

namespace aegis::render
{
namespace
{
int activeTexture = -1;
} // namespace

void initialize3DView(View3DConfig config)
{
    activeTexture = -1;
    aegis::hal::init3D(config);
}

void cleanup3DView()
{
    activeTexture = -1;
    aegis::hal::shutdown3D();
}

void renderTexturedBillboard(
    BillboardData bb, const int texture, bool faceCamera, ae::q20_12_t camX, ae::q20_12_t, ae::q20_12_t camZ)
{
    if (texture != -1 && texture != activeTexture)
    {
        aegis::hal::bindTexture3D(texture);
        activeTexture = texture;
    }
    aegis::hal::drawBillboard3D(
        bb.x, bb.y, bb.z, bb.halfWidth, bb.halfHeight, bb.u0, bb.v0, bb.u1, bb.v1, texture, faceCamera, camX, camZ);
}

void deleteTexture(int& texture)
{
    if (texture >= 0)
    {
        if (texture == activeTexture)
        {
            activeTexture = -1;
        }
        aegis::hal::destroyTexture3D(texture);
        texture = -1;
    }
}

void showBg(int bgId)
{
    aegis::hal::setBgVisible(bgId, true);
}

void hideBg(int bgId)
{
    aegis::hal::setBackdropColor(aegis::hal::Screen::MAIN, 0);
    aegis::hal::setBackdropColor(aegis::hal::Screen::SUB, 0);
    aegis::hal::setBgVisible(bgId, false);
}

namespace
{
constexpr int32_t ONE_Q12 = 1 << 12;

AE_ITCM_CODE int64_t isqrt64(int64_t v)
{
    if (v <= 0)
    {
        return 0;
    }

    const uint64_t n = static_cast<uint64_t>(v);
    if (n < 4)
    {
        return 1;
    }

    const int leadingZeros = std::countl_zero(n);
    const int bitLen = 64 - leadingZeros;
    uint64_t x = 1ULL << ((bitLen + 1) >> 1);

    for (int i = 0; i < 6; ++i)
    {
        uint64_t next = (x + n / x) >> 1;
        if (next >= x)
        {
            break;
        }
        x = next;
    }

    while (x * x > n)
    {
        --x;
    }
    return static_cast<int64_t>(x);
}

int16_t clampToInt16(int32_t v)
{
    if (v > 32767)
    {
        return 32767;
    }
    if (v < -32768)
    {
        return -32768;
    }
    return static_cast<int16_t>(v);
}
} // namespace

void renderModelComponent(MDL3Model& model, ae::q20_12_t scale)
{
    if (scale.raw_value() != ONE_Q12)
    {
        aegis::hal::scale3D(scale);
    }

    for (const Node& node : model.nodes)
    {
        renderModelNode(node, model.textures);
    }
}

void renderModelNode(const Node& node, const etl::vector<MDL3Texture, MAX_TEXTURE_COUNT>& textures)
{
    for (const SubListN& sl : node.subLists)
    {
        const int textureID =
            sl.texSlot >= 0 && static_cast<size_t>(sl.texSlot) < textures.size() ? textures[sl.texSlot].textureID : -1;
        if (textureID != activeTexture)
        {
            aegis::hal::bindTexture3D(textureID);
            activeTexture = textureID;
        }
        aegis::hal::drawDisplayList(sl.dlHandle);
    }
}

void renderModelComponent(MDL3Model& model,
                          ae::q20_12_t posX,
                          ae::q20_12_t posY,
                          ae::q20_12_t posZ,
                          uint32_t rotX,
                          uint32_t rotY,
                          uint32_t rotZ,
                          ae::q20_12_t scale)
{
    aegis::hal::pushMatrix3D();
    if (posX.raw_value() || posY.raw_value() || posZ.raw_value())
    {
        aegis::hal::translate3D(posX, posY, posZ);
    }
    if (rotX)
    {
        aegis::hal::rotateX3D(static_cast<int16_t>(rotX));
    }
    if (rotY)
    {
        aegis::hal::rotateY3D(static_cast<int16_t>(rotY));
    }
    if (rotZ)
    {
        aegis::hal::rotateZ3D(static_cast<int16_t>(rotZ));
    }
    if (scale.raw_value() != ONE_Q12)
    {
        aegis::hal::scale3D(scale);
    }

    for (const Node& node : model.nodes)
    {
        renderModelNode(node, model.textures);
    }

    aegis::hal::popMatrix3D();
}

void translateMatrix(int32_t x, int32_t y, int32_t z)
{
    aegis::hal::translateRaw3D(x, y, z);
}

void rotateMatrixEuler(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z)
{
    if (x.raw_value())
    {
        aegis::hal::rotateX3D(static_cast<int16_t>(x.raw_value()));
    }
    if (y.raw_value())
    {
        aegis::hal::rotateY3D(static_cast<int16_t>(y.raw_value()));
    }
    if (z.raw_value())
    {
        aegis::hal::rotateZ3D(static_cast<int16_t>(z.raw_value()));
    }
}

void rotateMatrixEuler(ae::angle16_t x, ae::angle16_t y, ae::angle16_t z)
{
    if (x)
    {
        aegis::hal::rotateX3D(x);
    }
    if (y)
    {
        aegis::hal::rotateY3D(y);
    }
    if (z)
    {
        aegis::hal::rotateZ3D(z);
    }
}

AE_ITCM_CODE void rotateMatrixQuaternion(int16_t x, int16_t y, int16_t z, int16_t w)
{
    const int32_t xx = (x * x) >> 11;
    const int32_t yy = (y * y) >> 11;
    const int32_t zz = (z * z) >> 11;
    const int32_t xy = (x * y) >> 11;
    const int32_t xz = (x * z) >> 11;
    const int32_t yz = (y * z) >> 11;
    const int32_t wx = (w * x) >> 11;
    const int32_t wy = (w * y) >> 11;
    const int32_t wz = (w * z) >> 11;

    const int32_t rotMatrix[9] = {
        4096 - (yy + zz),
        xy + wz,
        xz - wy,
        xy - wz,
        4096 - (xx + zz),
        yz + wx,
        xz + wy,
        yz - wx,
        4096 - (xx + yy),
    };

    aegis::hal::multMatrix3x3_3D(rotMatrix);
}

void scaleMatrix(ae::q20_12_t scale)
{
    aegis::hal::scale3D(scale);
}

void pushMatrix()
{
    aegis::hal::pushMatrix3D();
}

void popMatrix()
{
    aegis::hal::popMatrix3D();
}

void setMatrixModeModelView()
{
}

AE_ITCM_CODE PositionKey samplePosition(const std::pmr::vector<PositionKey>& keys, int16_t frame)
{
    if (keys.empty())
    {
        return DEFAULT_POSITION_KEY;
    }
    if (keys.size() == 1 || frame < keys.front().frame)
    {
        return keys.front();
    }
    if (frame >= keys.back().frame)
    {
        return keys.back();
    }

    for (size_t i = 0; i < keys.size() - 1; i++)
    {
        if (frame >= keys[i].frame && frame <= keys[i + 1].frame)
        {
            const int32_t span = static_cast<int32_t>(keys[i + 1].frame) - static_cast<int32_t>(keys[i].frame);
            if (span <= 0)
            {
                return keys[i];
            }
            const ae::q20_12_t t =
                ae::q20_12_t{static_cast<int32_t>(frame) - static_cast<int32_t>(keys[i].frame)} / ae::q20_12_t{span};

            PositionKey result;
            result.frame = frame;
            result.x = keys[i].x + static_cast<int32_t>(t * ae::q20_12_t{keys[i + 1].x - keys[i].x});
            result.y = keys[i].y + static_cast<int32_t>(t * ae::q20_12_t{keys[i + 1].y - keys[i].y});
            result.z = keys[i].z + static_cast<int32_t>(t * ae::q20_12_t{keys[i + 1].z - keys[i].z});
            return result;
        }
    }
    return keys.back();
}

AE_ITCM_CODE QuaternionKey sampleQuaternion(const std::pmr::vector<QuaternionKey>& keys, int16_t frame)
{
    if (keys.empty())
    {
        return DEFAULT_QUATERNION_KEY;
    }
    if (keys.size() == 1 || frame <= keys.front().frame)
    {
        return keys.front();
    }
    if (frame >= keys.back().frame)
    {
        return keys.back();
    }

    for (std::size_t i = 0; i + 1 < keys.size(); ++i)
    {
        if (frame >= keys[i].frame && frame <= keys[i + 1].frame)
        {
            if (frame == keys[i].frame)
            {
                return keys[i];
            }
            if (frame == keys[i + 1].frame)
            {
                return keys[i + 1];
            }

            const int32_t span = static_cast<int32_t>(keys[i + 1].frame) - static_cast<int32_t>(keys[i].frame);
            if (span <= 0)
            {
                return keys[i];
            }

            const int32_t elapsed = static_cast<int32_t>(frame) - static_cast<int32_t>(keys[i].frame);
            const ae::q20_12_t t = ae::q20_12_t::from_raw_value(
                static_cast<int32_t>((static_cast<int64_t>(elapsed) << 12) / static_cast<int64_t>(span)));

            const QuaternionKey& q1 = keys[i];
            int16_t q2x = keys[i + 1].x;
            int16_t q2y = keys[i + 1].y;
            int16_t q2z = keys[i + 1].z;
            int16_t q2w = keys[i + 1].w;

            const int64_t dot = static_cast<int64_t>(q1.x) * q2x + static_cast<int64_t>(q1.y) * q2y +
                                static_cast<int64_t>(q1.z) * q2z + static_cast<int64_t>(q1.w) * q2w;

            if (dot < 0)
            {
                q2x = static_cast<int16_t>(-q2x);
                q2y = static_cast<int16_t>(-q2y);
                q2z = static_cast<int16_t>(-q2z);
                q2w = static_cast<int16_t>(-q2w);
            }

            const ae::q20_12_t x1 = ae::q20_12_t::from_raw_value(q1.x);
            const ae::q20_12_t y1 = ae::q20_12_t::from_raw_value(q1.y);
            const ae::q20_12_t z1 = ae::q20_12_t::from_raw_value(q1.z);
            const ae::q20_12_t w1 = ae::q20_12_t::from_raw_value(q1.w);

            const ae::q20_12_t x2 = ae::q20_12_t::from_raw_value(q2x);
            const ae::q20_12_t y2 = ae::q20_12_t::from_raw_value(q2y);
            const ae::q20_12_t z2 = ae::q20_12_t::from_raw_value(q2z);
            const ae::q20_12_t w2 = ae::q20_12_t::from_raw_value(q2w);

            const int32_t rx = (x1 + t * (x2 - x1)).raw_value();
            const int32_t ry = (y1 + t * (y2 - y1)).raw_value();
            const int32_t rz = (z1 + t * (z2 - z1)).raw_value();
            const int32_t rw = (w1 + t * (w2 - w1)).raw_value();

            const int64_t lenSq12 = (static_cast<int64_t>(rx) * rx + static_cast<int64_t>(ry) * ry +
                                     static_cast<int64_t>(rz) * rz + static_cast<int64_t>(rw) * rw) >>
                                    12;
            if (lenSq12 <= 0)
            {
                return q1;
            }

            const int32_t len12 = static_cast<int32_t>(isqrt64(lenSq12 << 12));
            if (len12 <= 0)
            {
                return q1;
            }

            const int32_t invLen12 =
                static_cast<int32_t>((static_cast<int64_t>(ONE_Q12) << 12) / static_cast<int64_t>(len12));

            QuaternionKey result;
            result.frame = frame;
            result.x = clampToInt16(static_cast<int32_t>((static_cast<int64_t>(rx) * invLen12) >> 12));
            result.y = clampToInt16(static_cast<int32_t>((static_cast<int64_t>(ry) * invLen12) >> 12));
            result.z = clampToInt16(static_cast<int32_t>((static_cast<int64_t>(rz) * invLen12) >> 12));
            result.w = clampToInt16(static_cast<int32_t>((static_cast<int64_t>(rw) * invLen12) >> 12));
            return result;
        }
    }
    return keys.back();
}
} // namespace aegis::render
