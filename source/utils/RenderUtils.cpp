/**
 * @file    RenderUtils.cpp
 * @brief   Implements portable 2D/3D rendering helpers delegating to aegis::hal.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "RenderUtils.hpp"
#include "core/Logger.hpp"
#include "hal/Display2D.hpp"
#include "hal/Renderer3D.hpp"

namespace aegis::render
{
namespace
{
constexpr int32_t ONE_Q12 = 1 << 12;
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

bool uploadTexture(int& textureID, bool isRGBA, const int sizeX, const int sizeY, bool wrapRepeat, const void* texture)
{
    if (texture == nullptr)
    {
        logMessage(LogSeverity::WARNING, "Called with null texture data");
        return false;
    }

    if (textureID != -1 && textureID != 0)
    {
        aegis::hal::destroyTexture3D(textureID);
        textureID = -1;
    }

    textureID = aegis::hal::createTexture3D(
        static_cast<uint16_t>(sizeX), static_cast<uint16_t>(sizeY), texture, isRGBA, wrapRepeat);
    if (textureID < 0)
    {
        logMessage(LogSeverity::ERROR, "createTexture3D failed to upload texture");
        return false;
    }
    return true;
}

void renderModelComponent(MDL3Model& model)
{
    for (const Node& node : model.nodes)
    {
        for (const SubList_N& sl : node.subLists)
        {
            const int textureID = sl.texSlot >= 0 && static_cast<size_t>(sl.texSlot) < model.textures.size()
                                      ? model.textures[sl.texSlot].textureID
                                      : -1;
            renderDisplayList(sl.displayList.get(), textureID);
        }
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
        for (const SubList_N& sl : node.subLists)
        {
            const int textureID = sl.texSlot >= 0 && static_cast<size_t>(sl.texSlot) < model.textures.size()
                                      ? model.textures[sl.texSlot].textureID
                                      : -1;
            renderDisplayList(sl.displayList.get(), textureID);
        }
    }

    aegis::hal::popMatrix3D();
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

void renderDisplayList(const void* displayList, const int texture)
{
    if (!displayList)
    {
        return;
    }

    if (texture != -1 && texture != activeTexture)
    {
        aegis::hal::bindTexture3D(texture);
        activeTexture = texture;
    }

    aegis::hal::drawDisplayList(reinterpret_cast<aegis::hal::DisplayListHandle>(displayList));
}

void deleteTexture(int& texture)
{
    if (texture >= 0)
    {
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
} // namespace aegis::render
