/**
 * @file    MovementComponent.cpp
 * @brief   Implements 3D character movement, collision, and stair traversal.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "MovementComponent.hpp"
#include "core/Logger.hpp"
#include "hal/Input.hpp"
#include <cstdint>

// TODO: decouple camera with movement (so that movement can be used by other entities) (make a seperate component?)
// TODO: decouple animation controller with movement (make a seperate component?)

void MovementComponent::init()
{
    active = false;
}

void MovementComponent::setAnimationIndices(int walkAnimIndex, int idleAnimIndex)
{
    walkAnim = walkAnimIndex;
    idleAnim = idleAnimIndex;
}

void MovementComponent::destroy()
{
    active = false;
}

void MovementComponent::update(ae::q20_12_t, uint32_t keysHeld, CameraSystem* camera, bool enableCharacterAnim)
{
    ae::q20_12_t cameraAngle = camera != nullptr ? camera->getMovementAngle() : ae::q20_12_t{0};
    ae::q20_12_t forwardX;
    ae::q20_12_t forwardZ;
    ae::q20_12_t rightX;
    ae::q20_12_t rightZ;

    ae::q20_12_t deltaX{0};
    ae::q20_12_t deltaZ{0};

    ae::q20_12_t nextX;
    ae::q20_12_t nextZ;

    ae::q20_12_t angleRad;

    const ae::q20_12_t sinVal = ae::q20_12_t{ae::math::sin(cameraAngle)};
    const ae::q20_12_t cosVal = ae::q20_12_t{ae::math::cos(cameraAngle)};

    forwardX = -sinVal * config.speed;
    forwardZ = cosVal * config.speed;
    rightX = cosVal * config.speed;
    rightZ = sinVal * config.speed;

    int forwardInput = 0;
    int strafeInput = 0;

    if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::UP))
    {
        deltaX += forwardX;
        deltaZ += forwardZ;
        ++forwardInput;
    }

    if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::DOWN))
    {
        deltaX -= forwardX;
        deltaZ -= forwardZ;
        --forwardInput;
    }

    if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::RIGHT))
    {
        deltaX -= rightX;
        deltaZ -= rightZ;
        ++strafeInput;
    }

    if (keysHeld & aegis::hal::keyBit(aegis::hal::Key::LEFT))
    {
        deltaX += rightX;
        deltaZ += rightZ;
        --strafeInput;
    }

    if (deltaX != ae::q20_12_t{0} || deltaZ != ae::q20_12_t{0})
    {
        // set walking animation
        if (enableCharacterAnim && walkAnim >= 0 && (animationCtrl->getCurrentAnimIndex() != walkAnim))
        {
            animationCtrl->set(walkAnim, true);
        }

        // normalize diagonal movement to prevent faster speed
        if (forwardInput != 0 && strafeInput != 0)
        {
            constexpr ae::q20_12_t invSqrt2 = ae::q20_12_t::from_raw_value(2896);
            deltaX *= invSqrt2;
            deltaZ *= invSqrt2;
        }
    }
    else
    {
        // set idle animation
        if (enableCharacterAnim && idleAnim >= 0 && (animationCtrl->getCurrentAnimIndex() != idleAnim))
        {
            animationCtrl->set(idleAnim, true);
        }
    }
    animationCtrl->play();

    nextX = config.characterTranslate.x + deltaX;
    nextZ = config.characterTranslate.z + deltaZ;

    // try full movement first
    if (isTileWalkable(nextX, nextZ))
    {
        config.characterTranslate.x = nextX;
        config.characterTranslate.z = nextZ;
    }
    // if blocked, try X only (slide along Z wall)
    else if (isTileWalkable(nextX, config.characterTranslate.z))
    {
        config.characterTranslate.x = nextX;
    }
    // if blocked, try Z only (slide along X wall)
    else if (isTileWalkable(config.characterTranslate.x, nextZ))
    {
        config.characterTranslate.z = nextZ;
    }

    if (deltaX != ae::q20_12_t{0} || deltaZ != ae::q20_12_t{0})
    {
        constexpr ae::q20_12_t radToDeg = ae::q20_12_t::from_raw_value(234684);
        angleRad = ae::math::atan2(deltaX, deltaZ);
        config.characterFacingAngle = angleRad * radToDeg;
    }
    config.height = getGroundHeight(config.characterTranslate.x, config.characterTranslate.z);

    if (camera != nullptr)
    {
        camera->setCharacterPosition(isCharacterAt());
    }
}

void MovementComponent::configureMovement(const MovementConfig& config)
{
    this->config = config;
}

void MovementComponent::start()
{
    active = true;
}

void MovementComponent::stop()
{
    active = false;
}

CharacterPosition MovementComponent::isCharacterAt() const
{
    CharacterPosition charPos;

    charPos.x = config.characterTranslate.x;
    charPos.z = config.characterTranslate.z;
    charPos.y = config.height;
    charPos.facingAngle = config.characterFacingAngle;

    return charPos;
}

TileType MovementComponent::isTileAt() const
{
    int tileX = (int)(ae::math::div(config.characterTranslate.x + config.worldOffsetX, config.tileSize));
    int tileZ = (int)(ae::math::div(config.characterTranslate.z + config.worldOffsetZ, config.tileSize));
    return isTileAt(tileX, tileZ);
}

TileType MovementComponent::isTileAt(int tileX, int tileZ) const
{
    // default
    if (config.collisionMap == nullptr || tileX < 0 || tileX >= config.mapWidth || tileZ < 0 ||
        tileZ >= config.mapHeight)
    {
        return TileType::NO_COLLISION;
    }

    // else use collision data
    return (TileType)config.collisionMap[(tileZ * config.mapWidth) + tileX];
}

bool MovementComponent::isTileWalkable(ae::q20_12_t worldX, ae::q20_12_t worldZ) const
{
    if (config.tileSize <= ae::q20_12_t{0})
    {
        logMessage(LogSeverity::WARNING, "Invalid tileSize");
        return false;
    }

    constexpr ae::q20_12_t half = ae::q20_12_t::from_raw_value(2048);
    const ae::q20_12_t radiusX = config.characterSize.x * half;
    const ae::q20_12_t radiusZ = config.characterSize.z * half;
    const ae::q20_12_t minX = worldX - radiusX + config.worldOffsetX;
    const ae::q20_12_t maxX = worldX + radiusX + config.worldOffsetX;
    const ae::q20_12_t minZ = worldZ - radiusZ + config.worldOffsetZ;
    const ae::q20_12_t maxZ = worldZ + radiusZ + config.worldOffsetZ;
    if (minX < ae::q20_12_t{0} || minZ < ae::q20_12_t{0} || maxX >= config.tileSize * ae::q20_12_t{config.mapWidth} ||
        maxZ >= config.tileSize * ae::q20_12_t{config.mapHeight})
    {
        return false;
    }
    const int tileMinX = static_cast<int>(ae::math::div(minX, config.tileSize));
    const int tileMaxX = static_cast<int>(ae::math::div(maxX, config.tileSize));
    const int tileMinZ = static_cast<int>(ae::math::div(minZ, config.tileSize));
    const int tileMaxZ = static_cast<int>(ae::math::div(maxZ, config.tileSize));
    for (int z = tileMinZ; z <= tileMaxZ; z++)
    {
        for (int x = tileMinX; x <= tileMaxX; x++)
        {
            if (isTileAt(x, z) == TileType::COLLISION)
            {
                return false;
            }
        }
    }
    //until room has full 3d collision, refuse larger elevation
    //discontinuities at the edges of stair/landing regions
    //this is a guard, not a replacement for correctly joined regions
    if (config.stairCount > 0 || config.landingCount > 0)
    {
        const ae::q20_12_t heightChange = getGroundHeight(worldX, worldZ) - config.height;
        constexpr ae::q20_12_t maxStep = ae::q20_12_t::from_raw_value(328);
        if (heightChange > maxStep || heightChange < -maxStep)
        {
            return false;
        }
    }

    return true;
}

ae::q20_12_t MovementComponent::getGroundHeight(ae::q20_12_t x, ae::q20_12_t z) const
{
    for (int i = 0; i < config.stairCount; ++i)
    {
        const auto& s = config.stairs[i];

        const ae::q20_12_t dx = s.x1 - s.x0;
        const ae::q20_12_t dz = s.z1 - s.z0;
        const ae::q20_12_t len2 = dx * dx + dz * dz;

        if (len2 == ae::q20_12_t{0})
        {
            continue;
        }

        const ae::q20_12_t px = x - s.x0;
        const ae::q20_12_t pz = z - s.z0;

        //Projection onto the staircase direction.
        const ae::q20_12_t dot = px * dx + pz * dz;

        if (dot < ae::q20_12_t{0} || dot > len2)
        {
            continue;
        }

        //Perpendicular distance from the staircase.
        const ae::q20_12_t cross = px * dz - pz * dx;

        if (cross * cross > s.halfWidth * s.halfWidth * len2)
        {
            continue;
        }

        const ae::q20_12_t t = ae::math::div(dot, len2);
        return s.y0 + t * (s.y1 - s.y0);
    }

    for (int i = 0; i < config.landingCount; ++i)
    {
        const auto& f = config.landings[i];

        if (x >= f.minX && x <= f.maxX && z >= f.minZ && z <= f.maxZ)
        {
            return f.height;
        }
    }

    return config.baseHeight;
}
