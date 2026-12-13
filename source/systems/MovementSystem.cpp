/**
 * @file    MovementSystem.cpp
 * @brief   Implements pure ECS 3D character movement, collision, and stair traversal.
 * @author  Taha Rashid (TheBossT910 / thebosst)
 */

#include "systems/MovementSystem.hpp"

#include "core/Logger.hpp"
#include "hal/Input.hpp"
#include "systems/ModelAnimatorSystem.hpp"
#include "utils/MathUtils.hpp"

namespace aegis::movement
{

void configure(aegis::components::Movement& movement, const MovementConfig& config)
{
    movement.config = config;
}

void setAnimationIndices(aegis::components::Movement& movement, int walkAnimIndex, int idleAnimIndex)
{
    movement.walkAnim = walkAnimIndex;
    movement.idleAnim = idleAnimIndex;
}

void start(aegis::components::Movement& movement)
{
    movement.active = true;
}

void stop(aegis::components::Movement& movement)
{
    movement.active = false;
}

void reset(aegis::components::Movement& movement)
{
    movement.active = false;
}

void update(aegis::components::Movement& movement,
            aegis::components::Transform* transform,
            ae::q20_12_t /*dt*/,
            uint32_t keysHeld,
            CameraSystem* camera,
            bool enableCharacterAnim,
            aegis::components::ModelAnimator* animator)
{
    auto& config = movement.config;

    const ae::q20_12_t cameraAngle = camera != nullptr ? camera->getMovementAngle() : ae::q20_12_t{0};
    const ae::q20_12_t sinVal = ae::q20_12_t{ae::math::sin(cameraAngle)};
    const ae::q20_12_t cosVal = ae::q20_12_t{ae::math::cos(cameraAngle)};

    const ae::q20_12_t forwardX = -sinVal * config.speed;
    const ae::q20_12_t forwardZ = cosVal * config.speed;
    const ae::q20_12_t rightX = cosVal * config.speed;
    const ae::q20_12_t rightZ = sinVal * config.speed;

    ae::q20_12_t deltaX{0};
    ae::q20_12_t deltaZ{0};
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
        if (enableCharacterAnim && animator != nullptr && movement.walkAnim >= 0 &&
            (aegis::modelAnimator::getCurrentAnimationIndex(*animator) != static_cast<uint8_t>(movement.walkAnim)))
        {
            aegis::modelAnimator::switchAnimation(*animator, static_cast<uint8_t>(movement.walkAnim), true);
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
        if (enableCharacterAnim && animator != nullptr && movement.idleAnim >= 0 &&
            (aegis::modelAnimator::getCurrentAnimationIndex(*animator) != static_cast<uint8_t>(movement.idleAnim)))
        {
            aegis::modelAnimator::switchAnimation(*animator, static_cast<uint8_t>(movement.idleAnim), true);
        }
    }

    const ae::q20_12_t nextX = config.characterTranslate.x + deltaX;
    const ae::q20_12_t nextZ = config.characterTranslate.z + deltaZ;

    // try full movement first
    if (isTileWalkable(movement, nextX, nextZ))
    {
        config.characterTranslate.x = nextX;
        config.characterTranslate.z = nextZ;
    }
    // if blocked, try X only (slide along Z wall)
    else if (isTileWalkable(movement, nextX, config.characterTranslate.z))
    {
        config.characterTranslate.x = nextX;
    }
    // if blocked, try Z only (slide along X wall)
    else if (isTileWalkable(movement, config.characterTranslate.x, nextZ))
    {
        config.characterTranslate.z = nextZ;
    }

    if (deltaX != ae::q20_12_t{0} || deltaZ != ae::q20_12_t{0})
    {
        constexpr ae::q20_12_t radToDeg = ae::q20_12_t::from_raw_value(234684);
        const ae::q20_12_t angleRad = ae::math::atan2(deltaX, deltaZ);
        config.characterFacingAngle = angleRad * radToDeg;
    }

    config.height = getGroundHeight(movement, config.characterTranslate.x, config.characterTranslate.z);

    if (transform != nullptr)
    {
        transform->x = config.characterTranslate.x;
        transform->y = config.height;
        transform->z = config.characterTranslate.z;
        transform->facingAngle = config.characterFacingAngle;
    }

    if (camera != nullptr)
    {
        camera->setCharacterPosition(getPosition(movement));
    }
}

CharacterPosition getPosition(const aegis::components::Movement& movement)
{
    CharacterPosition charPos;
    charPos.x = movement.config.characterTranslate.x;
    charPos.z = movement.config.characterTranslate.z;
    charPos.y = movement.config.height;
    charPos.facingAngle = movement.config.characterFacingAngle;
    return charPos;
}

TileType getCurrentTile(const aegis::components::Movement& movement)
{
    const int tileX = static_cast<int>(
        ae::math::div(movement.config.characterTranslate.x + movement.config.worldOffsetX, movement.config.tileSize));
    const int tileZ = static_cast<int>(
        ae::math::div(movement.config.characterTranslate.z + movement.config.worldOffsetZ, movement.config.tileSize));
    return getTileAt(movement, tileX, tileZ);
}

TileType getTileAt(const aegis::components::Movement& movement, int tileX, int tileZ)
{
    const auto& config = movement.config;
    if (config.collisionMap == nullptr || tileX < 0 || tileX >= config.mapWidth || tileZ < 0 ||
        tileZ >= config.mapHeight)
    {
        return TileType::NO_COLLISION;
    }

    return static_cast<TileType>(config.collisionMap[(tileZ * config.mapWidth) + tileX]);
}

bool isTileWalkable(const aegis::components::Movement& movement, ae::q20_12_t worldX, ae::q20_12_t worldZ)
{
    const auto& config = movement.config;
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

    for (int z = tileMinZ; z <= tileMaxZ; ++z)
    {
        for (int x = tileMinX; x <= tileMaxX; ++x)
        {
            if (getTileAt(movement, x, z) == TileType::COLLISION)
            {
                return false;
            }
        }
    }

    // until room has full 3d collision, refuse larger elevation
    // discontinuities at the edges of stair/landing regions
    // this is a guard, not a replacement for correctly joined regions
    if (config.stairCount > 0 || config.landingCount > 0)
    {
        const ae::q20_12_t heightChange = getGroundHeight(movement, worldX, worldZ) - config.height;
        constexpr ae::q20_12_t maxStep = ae::q20_12_t::from_raw_value(328);
        if (heightChange > maxStep || heightChange < -maxStep)
        {
            return false;
        }
    }

    return true;
}

ae::q20_12_t getGroundHeight(const aegis::components::Movement& movement, ae::q20_12_t x, ae::q20_12_t z)
{
    const auto& config = movement.config;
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

        // Projection onto the staircase direction.
        const ae::q20_12_t dot = px * dx + pz * dz;
        if (dot < ae::q20_12_t{0} || dot > len2)
        {
            continue;
        }

        // Perpendicular distance from the staircase.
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

} // namespace aegis::movement

void movementSystem(
    entt::registry& registry, ae::q20_12_t dt, uint32_t keysHeld, CameraSystem* camera, bool enableCharacterAnim)
{
    for (auto [entity, movement] : registry.view<aegis::components::Movement>().each())
    {
        if (!movement.active)
        {
            continue;
        }
        auto* transform = registry.try_get<aegis::components::Transform>(entity);
        auto* animator = registry.try_get<aegis::components::ModelAnimator>(entity);
        aegis::movement::update(movement, transform, dt, keysHeld, camera, enableCharacterAnim, animator);
    }
}
