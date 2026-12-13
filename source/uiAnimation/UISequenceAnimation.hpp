/**
 * @file UISequenceAnimation.hpp
 * @brief Ordered groups of UI animations (sequential steps, parallel joins) backed by UIAnimator's fixed slot pool.
 * @author Oles Gedz (olesgedz)
 */

#pragma once

#include "uiAnimation/UIAnimation.hpp"
#include "uiAnimation/UIAnimationHandle.hpp"
#include "uiAnimation/UICallbackAnimation.hpp"
#include "uiAnimation/UIDelayAnimation.hpp"
#include "uiAnimation/UIPropertyAnimation.hpp"

#include <cstdint>
#include <etl/vector.h>
#include <utility>

class UIAnimator;

/**
 * @brief Reference to a sequence slot built by UISequenceBuilder::build().
 */
struct UISequenceRef
{
    static constexpr uint8_t INVALID_SLOT = 0xFF;
    uint8_t slot = INVALID_SLOT;
};

/**
 * @brief Plays groups of pool-indexed child animations: each step waits until all in the group finish.
 */
class UISequenceAnimation : public UIAnimation
{
  public:
    static constexpr std::size_t MAX_STEPS = 8;
    static constexpr std::size_t MAX_ANIMATIONS_PER_STEP = 4;
    static constexpr uint8_t INVALID_SLOT = 0xFF;
    using Group = etl::vector<uint8_t, MAX_ANIMATIONS_PER_STEP>;

    explicit UISequenceAnimation(UIAnimator* animOwner = nullptr) : owner(animOwner)
    {
    }

    bool appendGroup(uint8_t childSlot)
    {
        if (childSlot == INVALID_SLOT || steps.full())
        {
            return false;
        }

        Group group;
        group.push_back(childSlot);
        steps.push_back(group);
        return true;
    }

    bool joinGroup(uint8_t childSlot)
    {
        if (childSlot == INVALID_SLOT)
        {
            return false;
        }
        if (steps.empty())
        {
            return appendGroup(childSlot);
        }

        if (steps.back().full())
        {
            return false;
        }
        steps.back().push_back(childSlot);
        return true;
    }

    const etl::vector<Group, MAX_STEPS>& getSteps() const
    {
        return steps;
    }

    void reverse() override
    {
        // Not reversing whole sequences; individual property steps handle reverse.
    }

    void reset() override;

  protected:
    bool onUpdate(ae::q20_12_t dt) override;

  private:
    etl::vector<Group, MAX_STEPS> steps;
    int currentStep = 0;
    UIAnimator* owner = nullptr;
};

/**
 * @brief Fluent builder for UISequenceAnimation. Allocates slots directly inside its owning UIAnimator.
 */
class UISequenceBuilder
{
  public:
    explicit UISequenceBuilder(UIAnimator* animOwner = nullptr);
    ~UISequenceBuilder();

    UISequenceBuilder(const UISequenceBuilder&) = delete;
    UISequenceBuilder& operator=(const UISequenceBuilder&) = delete;

    UISequenceBuilder(UISequenceBuilder&& other) noexcept
        : owner(other.owner), slot(other.slot), ownsSlot(other.ownsSlot)
    {
        other.slot = UISequenceRef::INVALID_SLOT;
        other.ownsSlot = false;
    }

    UISequenceBuilder& operator=(UISequenceBuilder&& other) noexcept;

    template <typename T> UISequenceBuilder& append(const UIPropertyAnimationBuilder<T>& b)
    {
        return append(b.build());
    }

    template <typename T> UISequenceBuilder& append(UIPropertyAnimation<T> anim);
    UISequenceBuilder& append(UIDelayAnimation anim);
    UISequenceBuilder& append(UICallbackAnimation anim);
    UISequenceBuilder& append(UISequenceRef subSeq);
    UISequenceBuilder& append(UISequenceBuilder&& subSeq);

    template <typename Arg> UISequenceBuilder& then(Arg&& arg)
    {
        return append(std::forward<Arg>(arg));
    }

    template <typename T> UISequenceBuilder& join(const UIPropertyAnimationBuilder<T>& b)
    {
        return join(b.build());
    }

    template <typename T> UISequenceBuilder& join(UIPropertyAnimation<T> anim);
    UISequenceBuilder& join(UIDelayAnimation anim);
    UISequenceBuilder& join(UICallbackAnimation anim);
    UISequenceBuilder& join(UISequenceRef subSeq);
    UISequenceBuilder& join(UISequenceBuilder&& subSeq);

    UISequenceBuilder& repeat(UIRepeatMode mode, int count = -1);

    UISequenceBuilder& loop(int count = -1)
    {
        return repeat(UIRepeatMode::LOOP, count);
    }

    UISequenceBuilder& pingPong(int count = -1)
    {
        return repeat(UIRepeatMode::PING_PONG, count);
    }

    UISequenceRef build()
    {
        ownsSlot = false;
        const uint8_t builtSlot = slot;
        slot = UISequenceRef::INVALID_SLOT;
        return UISequenceRef{builtSlot};
    }

    UIAnimationHandle start();

  private:
    UIAnimator* owner = nullptr;
    uint8_t slot = UISequenceRef::INVALID_SLOT;
    bool ownsSlot = false;
};
