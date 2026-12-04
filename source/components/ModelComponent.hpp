/**
 * @file ModelComponent.hpp
 * @brief Orchestrates rendering models from a 3D model file.
 *
 * @author Gregory Munro (ggmini)
 */

#pragma once
#include "utils/RenderUtils.hpp"

#include <memory>
#include <string>

class ModelComponent
{
  public:
    bool active = false;

    void init()
    {
    }

    /**
     * @brief Sets active to false on component destruction
     */
    void destroy();

    /**
     * @brief Draws the mesh to the screen every frame.
     */
    void update(ae::q20_12_t /*dt*/);

    /**
     * @brief Loads a mesh from a file into memory.
     * @param meshFilePath The path to the mesh file to load.
     * @return true if the mesh was successfully loaded, false otherwise.
     */
    bool loadMesh(std::string* meshFilePath);

    /**
     * @brief Draws the loaded mesh to the screen.
     */
    void drawMesh();

  private:
    std::unique_ptr<MDL3Model> model;

    /**
     * @brief Loads a texture header from the file buffer into memory.
     * @param buffer The file buffer to read from.
     * @param tex The texture object to populate with the header data.
     * @return true if the header was successfully loaded, false otherwise.
     */
    bool loadTextureHeader(FILE* f, MDL3Texture& tex);
    /**
     * @brief Loads an embedded texture from the file buffer and uploads it to the GPU.
     * @param buffer The file buffer to read from.
     * @param tex The texture object to populate with the texture data.
     * @return true if the texture was successfully loaded and uploaded, false otherwise.
     *
     * @note The function allocates a 32-bit aligned buffer for the GPU upload and frees it after use.
     */
    bool loadTexture(FILE* f, MDL3Texture& tex);
};
