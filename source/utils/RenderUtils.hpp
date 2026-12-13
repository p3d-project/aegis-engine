/**
 * @file RenderUtils.hpp
 * @brief Hardware-specific 2D/3D rendering utilities
 * @author Gregory Munro (ggmini)
 */

#pragma once
#include "types/EnvironmentTypes.hpp"
#include "types/ModelTypes.hpp"
#include "types/RenderTypes.hpp"
#include "utils/MathUtils.hpp"
#include <nds.h>

namespace aegis::render
{

/**
     * @brief Initialize a new 3D view.
     * @param config The configuration for the 3D view.
     *
     * @details This function initializes the 3D view with the specified configuration.
     * It does all of the general configuration, and also activates Fog and Outlines if they are present in the configuration.
     *
     * @note This function will check config.outlineColor and config.fogColor.red respectively to determine if outlines or fog need to be enabled.
     * If these values are -1, then that feature will not be enabled. The general setting for these features is not affected.
     * This means if these values are -1, GL_FOG or GL_OUTLINE should not be activated in config.settings, else they will work off default data.
     * In turn GL_FOG or GL_OUTLINE will need to be activated in config.settings if they are desired, as this is not handled automatically.
     */
void initialize3DView(View3DConfig config);

/**
     * @brief Cleans up the 3D view, resetting the state.
     */
void cleanup3DView();

/**
     * @brief Uploads a texture to the GPU.
     *
     * @param textureID The ID of the texture to upload.
     * @param texType The type of the texture to upload (i.e. RGB16, RGBA, ...).
     * @param sizeX The width of the texture in pixels.
     * @param sizeY The height of the texture in pixels.
     * @param param The parameters of the texture.
     * @param bitmap Pointer to the texture data to load.
     * @return True if the texture was successfully uploaded, false otherwise.
     *
     * @note Will delete old texture if textureID is not -1, and will set textureID to the new texture ID.
     */
bool uploadTexture(int& textureID,
                   const GL_TEXTURE_TYPE_ENUM texType,
                   const int sizeX,
                   const int sizeY,
                   int param,
                   const void* bitmap);

/**
     * @brief Renders a textured billboard.
     *
     * @param bb The billboard data to render.
     * @param texture The ID of the texture to use for rendering.
     * @param faceCamera Whether the billboard should face the camera.
     * @param camX The X position of the camera.
     * @param camY The Y position of the camera.
     * @param camZ The Z position of the camera.
     */
void renderTexturedBillboard(
    BillboardData bb, const int texture, bool faceCamera, ae::q20_12_t camX, ae::q20_12_t camY, ae::q20_12_t camZ);

/**
     * @brief Renders a textured display list.
     *
     * @param displayList Pointer to the display list to render.
     * @param texture The ID of the texture to use for rendering.
     */
void renderDisplayList(const void* displayList, const int texture);

/**
     * @brief Deletes a texture from the GPU and resets its ID.
     * @param texture The ID of the texture to delete. This will be set to -1 after deletion.
     */
void deleteTexture(int& texture);

/**
     * @brief Shows the specified background layer
     * @param bgId background layer to show
     */
void showBg(int bgId);

/**
 * @brief Hides the specified background layer
 * @param bgId background layer to hide
 */
void hideBg(int bgId);

/**
 * @brief Renders a static MDL3 model at the origin with optional uniform scale.
 */
void renderModelComponent(MDL3Model& model, ae::q20_12_t scale = ae::q20_12_t{1});

/**
 * @brief Renders a static MDL3 model with world position, Euler rotation, and uniform scale.
 */
void renderModelComponent(MDL3Model& model,
                          ae::q20_12_t posX,
                          ae::q20_12_t posY,
                          ae::q20_12_t posZ,
                          uint32_t rotX,
                          uint32_t rotY,
                          uint32_t rotZ,
                          ae::q20_12_t scale = ae::q20_12_t{1});

/**
 * @brief Renders a single node of an MDL3 model.
 */
void renderModelNode(const Node& node, const etl::vector<MDL3Texture, MAX_TEXTURE_COUNT>& textures);

void translateMatrix(int32_t x, int32_t y, int32_t z);
void rotateMatrixEuler(ae::q20_12_t x, ae::q20_12_t y, ae::q20_12_t z);
void rotateMatrixEuler(ae::angle16_t x, ae::angle16_t y, ae::angle16_t z);
void rotateMatrixQuaternion(int16_t x, int16_t y, int16_t z, int16_t w);
void scaleMatrix(ae::q20_12_t scale);
void pushMatrix();
void popMatrix();
void setMatrixModeModelView();

PositionKey samplePosition(const std::pmr::vector<PositionKey>& keys, int16_t frame);
QuaternionKey sampleQuaternion(const std::pmr::vector<QuaternionKey>& keys, int16_t frame);
} // namespace aegis::render
