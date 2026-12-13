/**
 * @file UIAnimator.hpp
 * @brief Runs a fixed-capacity pool of concurrent UI animations with zero heap allocation.
 * @author Oles Gedz (olesgedz)
 */

#pragma once

#include "uiAnimation/UIAnimation.hpp"
#include "uiAnimation/UIAnimationHandle.hpp"
#include "uiAnimation/UICallbackAnimation.hpp"
#include "uiAnimation/UIDelayAnimation.hpp"
#include "uiAnimation/UIPropertyAnimation.hpp"
#include "uiAnimation/UISequenceAnimation.hpp"

#include <cstdint>
#include <etl/array.h>
#include <etl/delegate.h>
#include <etl/variant.h>
#include <type_traits>
#include <utility>

/**
 * @brief Owns and ticks active UI animations inside a fixed-capacity slot pool. Safe against cancel-during-tick.
 */
class UIAnimator
{
  public:
    static constexpr std::size_t MAX_SLOTS = 32;
    static constexpr uint8_t INVALID_SLOT = 0xFF;

    template <typename T> UIPropertyAnimationBuilder<T> animate(T& target)
    {
        return UIPropertyAnimationBuilder<T>(target, this);
    }

    UISequenceBuilder sequence()
    {
        return UISequenceBuilder(this);
    }

    UICallbackAnimation call(etl::delegate<void()> fn) const
    {
        return UICallbackAnimation(fn);
    }

    UIDelayAnimation delay(int ms) const
    {
        return UIDelayAnimation(ms);
    }

    template <typename Anim>
        requires(!std::is_same_v<std::decay_t<Anim>, UISequenceRef>)
    UIAnimationHandle play(Anim&& anim)
    {
        const uint8_t idx = allocateSlot(std::forward<Anim>(anim), true, updating);
        if (idx == INVALID_SLOT)
        {
            return UIAnimationHandle();
        }
        return UIAnimationHandle(this, idx, slots[idx].generation);
    }

    UIAnimationHandle play(UISequenceRef ref)
    {
        return startSequenceSlot(ref.slot);
    }

    /**
     * @brief Advances all active root animations by @p dt seconds (Q20.12).
     */
    void update(ae::q20_12_t dt)
    {
        updating = true;

        for (uint8_t i = 0; i < MAX_SLOTS; ++i)
        {
            if (!slots[i].inUse || !slots[i].isRoot || slots[i].isPending)
            {
                continue;
            }
            UIAnimation* anim = slotAnimation(slots[i]);
            if (anim == nullptr || anim->tick(dt))
            {
                freeSlot(i);
            }
        }

        updating = false;

        if (pendingCancelAll)
        {
            pendingCancelAll = false;
            for (uint8_t i = 0; i < MAX_SLOTS; ++i)
            {
                if (slots[i].inUse)
                {
                    freeSlot(i);
                }
            }
            return;
        }

        for (uint8_t i = 0; i < MAX_SLOTS; ++i)
        {
            if (!slots[i].inUse || !slots[i].isRoot)
            {
                continue;
            }
            UIAnimation* anim = slotAnimation(slots[i]);
            if (anim == nullptr || anim->isCancelled() || anim->isDone())
            {
                freeSlot(i);
            }
            else if (slots[i].isPending)
            {
                slots[i].isPending = false;
            }
        }
    }

    void cancelAll()
    {
        for (uint8_t i = 0; i < MAX_SLOTS; ++i)
        {
            if (slots[i].inUse)
            {
                if (UIAnimation* anim = slotAnimation(slots[i]))
                {
                    anim->cancel();
                }
            }
        }

        if (updating)
        {
            pendingCancelAll = true;
            return;
        }

        for (uint8_t i = 0; i < MAX_SLOTS; ++i)
        {
            if (slots[i].inUse)
            {
                freeSlot(i);
            }
        }
    }

  private:
    friend class UIAnimationHandle;
    friend class UISequenceAnimation;
    friend class UISequenceBuilder;

    using AnimationStorage = etl::variant<etl::monostate,
                                          UIPropertyAnimation<int>,
                                          UIPropertyAnimation<ae::q20_12_t>,
                                          UIPropertyAnimation<Point2D<int>>,
                                          UIPropertyAnimation<Point2D<ae::q20_12_t>>,
                                          UIDelayAnimation,
                                          UICallbackAnimation,
                                          UISequenceAnimation>;

    struct Slot
    {
        AnimationStorage storage;
        uint16_t generation = 1;
        bool inUse = false;
        bool isRoot = false;
        bool isPending = false;
    };

    static void bumpGeneration(Slot& s)
    {
        ++s.generation;
        if (s.generation == 0)
        {
            s.generation = 1;
        }
    }

    static UIAnimation* slotAnimation(Slot& s)
    {
        return etl::visit(
            [](auto& val) -> UIAnimation*
            {
                if constexpr (std::is_same_v<std::decay_t<decltype(val)>, etl::monostate>)
                {
                    return nullptr;
                }
                else
                {
                    return &val;
                }
            },
            s.storage);
    }

    static const UIAnimation* slotAnimation(const Slot& s)
    {
        return etl::visit(
            [](const auto& val) -> const UIAnimation*
            {
                if constexpr (std::is_same_v<std::decay_t<decltype(val)>, etl::monostate>)
                {
                    return nullptr;
                }
                else
                {
                    return &val;
                }
            },
            s.storage);
    }

    template <typename Anim> uint8_t allocateSlot(Anim&& anim, bool asRoot, bool asPending)
    {
        for (uint8_t i = 0; i < MAX_SLOTS; ++i)
        {
            if (!slots[i].inUse)
            {
                slots[i].storage.template emplace<std::decay_t<Anim>>(std::forward<Anim>(anim));
                slots[i].inUse = true;
                slots[i].isRoot = asRoot;
                slots[i].isPending = asPending;
                return i;
            }
        }
        return INVALID_SLOT;
    }

    void freeSlot(uint8_t idx)
    {
        if (idx >= MAX_SLOTS || !slots[idx].inUse)
        {
            return;
        }
        if (auto* seq = etl::get_if<UISequenceAnimation>(&slots[idx].storage))
        {
            const auto stepsCopy = seq->getSteps();
            slots[idx].storage.emplace<etl::monostate>();
            slots[idx].inUse = false;
            slots[idx].isRoot = false;
            slots[idx].isPending = false;
            bumpGeneration(slots[idx]);
            for (const auto& group : stepsCopy)
            {
                for (uint8_t childIdx : group)
                {
                    freeSlot(childIdx);
                }
            }
            return;
        }
        slots[idx].storage.emplace<etl::monostate>();
        slots[idx].inUse = false;
        slots[idx].isRoot = false;
        slots[idx].isPending = false;
        bumpGeneration(slots[idx]);
    }

    UIAnimation* resolveSlot(uint8_t idx, uint16_t gen)
    {
        if (idx >= MAX_SLOTS || !slots[idx].inUse || slots[idx].generation != gen)
        {
            return nullptr;
        }
        return slotAnimation(slots[idx]);
    }

    const UIAnimation* resolveSlot(uint8_t idx, uint16_t gen) const
    {
        if (idx >= MAX_SLOTS || !slots[idx].inUse || slots[idx].generation != gen)
        {
            return nullptr;
        }
        return slotAnimation(slots[idx]);
    }

    void cancelSlot(uint8_t idx, uint16_t gen)
    {
        if (UIAnimation* anim = resolveSlot(idx, gen))
        {
            anim->cancel();
            if (!updating)
            {
                freeSlot(idx);
            }
        }
    }

    void pauseSlot(uint8_t idx, uint16_t gen)
    {
        if (UIAnimation* anim = resolveSlot(idx, gen))
        {
            anim->pause();
        }
    }

    void resumeSlot(uint8_t idx, uint16_t gen)
    {
        if (UIAnimation* anim = resolveSlot(idx, gen))
        {
            anim->resume();
        }
    }

    void reverseSlot(uint8_t idx, uint16_t gen)
    {
        if (UIAnimation* anim = resolveSlot(idx, gen))
        {
            anim->reverse();
        }
    }

    bool isSlotValid(uint8_t idx, uint16_t gen) const
    {
        const UIAnimation* anim = resolveSlot(idx, gen);
        return anim != nullptr && !anim->isCancelled() && !anim->isDone();
    }

    bool isSlotPlaying(uint8_t idx, uint16_t gen) const
    {
        const UIAnimation* anim = resolveSlot(idx, gen);
        return anim != nullptr && !anim->isCancelled() && !anim->isPaused() && !anim->isDone();
    }

    uint8_t allocateSequenceSlot()
    {
        return allocateSlot(UISequenceAnimation(this), false, false);
    }

    void appendSlotToSequence(uint8_t seqSlot, uint8_t childSlot)
    {
        if (seqSlot >= MAX_SLOTS || !slots[seqSlot].inUse || childSlot == INVALID_SLOT)
        {
            freeSlot(childSlot);
            return;
        }
        auto* seq = etl::get_if<UISequenceAnimation>(&slots[seqSlot].storage);
        if (!seq || !seq->appendGroup(childSlot))
        {
            freeSlot(childSlot);
        }
    }

    void joinSlotToSequence(uint8_t seqSlot, uint8_t childSlot)
    {
        if (seqSlot >= MAX_SLOTS || !slots[seqSlot].inUse || childSlot == INVALID_SLOT)
        {
            freeSlot(childSlot);
            return;
        }
        auto* seq = etl::get_if<UISequenceAnimation>(&slots[seqSlot].storage);
        if (!seq || !seq->joinGroup(childSlot))
        {
            freeSlot(childSlot);
        }
    }

    void setSequenceRepeat(uint8_t seqSlot, UIRepeatMode mode, int count)
    {
        if (seqSlot < MAX_SLOTS && slots[seqSlot].inUse)
        {
            if (auto* seq = etl::get_if<UISequenceAnimation>(&slots[seqSlot].storage))
            {
                seq->setRepeat(mode, count);
            }
        }
    }

    UIAnimationHandle startSequenceSlot(uint8_t seqSlot)
    {
        if (seqSlot >= MAX_SLOTS || !slots[seqSlot].inUse)
        {
            return UIAnimationHandle();
        }
        slots[seqSlot].isRoot = true;
        slots[seqSlot].isPending = updating;
        return UIAnimationHandle(this, seqSlot, slots[seqSlot].generation);
    }

    bool tickChildSlot(uint8_t childSlot, ae::q20_12_t dt)
    {
        if (childSlot >= MAX_SLOTS || !slots[childSlot].inUse)
        {
            return true;
        }
        UIAnimation* anim = slotAnimation(slots[childSlot]);
        return anim == nullptr || anim->tick(dt);
    }

    void resetChildSlot(uint8_t childSlot)
    {
        if (childSlot < MAX_SLOTS && slots[childSlot].inUse)
        {
            if (UIAnimation* anim = slotAnimation(slots[childSlot]))
            {
                anim->reset();
            }
        }
    }

    etl::array<Slot, MAX_SLOTS> slots;
    bool updating = false;
    bool pendingCancelAll = false;
};

inline void UIAnimationHandle::cancel()
{
    if (owner_ != nullptr)
    {
        owner_->cancelSlot(slot_, gen_);
    }
}

inline void UIAnimationHandle::pause()
{
    if (owner_ != nullptr)
    {
        owner_->pauseSlot(slot_, gen_);
    }
}

inline void UIAnimationHandle::resume()
{
    if (owner_ != nullptr)
    {
        owner_->resumeSlot(slot_, gen_);
    }
}

inline void UIAnimationHandle::reverse()
{
    if (owner_ != nullptr)
    {
        owner_->reverseSlot(slot_, gen_);
    }
}

inline bool UIAnimationHandle::isValid() const
{
    return owner_ != nullptr && owner_->isSlotValid(slot_, gen_);
}

inline bool UIAnimationHandle::isPlaying() const
{
    return owner_ != nullptr && owner_->isSlotPlaying(slot_, gen_);
}

template <typename T> UIAnimationHandle UIPropertyAnimationBuilder<T>::start()
{
    if (owner == nullptr)
    {
        return UIAnimationHandle();
    }
    return owner->play(build());
}

inline void UISequenceAnimation::reset()
{
    UIAnimation::reset();
    currentStep = 0;
    if (owner == nullptr)
    {
        return;
    }
    for (const auto& group : steps)
    {
        for (uint8_t childSlot : group)
        {
            owner->resetChildSlot(childSlot);
        }
    }
}

inline bool UISequenceAnimation::onUpdate(ae::q20_12_t dt)
{
    if (owner == nullptr || currentStep >= static_cast<int>(steps.size()))
    {
        return true;
    }

    Group& group = steps[currentStep];
    bool allDone = true;
    for (uint8_t childSlot : group)
    {
        if (!owner->tickChildSlot(childSlot, dt))
        {
            allDone = false;
        }
    }
    if (allDone)
    {
        ++currentStep;
    }

    return currentStep >= static_cast<int>(steps.size());
}

inline UISequenceBuilder::UISequenceBuilder(UIAnimator* animOwner) : owner(animOwner)
{
    if (owner != nullptr)
    {
        slot = owner->allocateSequenceSlot();
        ownsSlot = (slot != UISequenceRef::INVALID_SLOT);
    }
}

inline UISequenceBuilder::~UISequenceBuilder()
{
    if (ownsSlot && owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->freeSlot(slot);
    }
}

inline UISequenceBuilder& UISequenceBuilder::operator=(UISequenceBuilder&& other) noexcept
{
    if (this != &other)
    {
        if (ownsSlot && owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
        {
            owner->freeSlot(slot);
        }
        owner = other.owner;
        slot = other.slot;
        ownsSlot = other.ownsSlot;
        other.slot = UISequenceRef::INVALID_SLOT;
        other.ownsSlot = false;
    }
    return *this;
}

template <typename T> inline UISequenceBuilder& UISequenceBuilder::append(UIPropertyAnimation<T> anim)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->appendSlotToSequence(slot, owner->allocateSlot(std::move(anim), false, false));
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::append(UIDelayAnimation anim)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->appendSlotToSequence(slot, owner->allocateSlot(std::move(anim), false, false));
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::append(UICallbackAnimation anim)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->appendSlotToSequence(slot, owner->allocateSlot(std::move(anim), false, false));
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::append(UISequenceRef subSeq)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT && subSeq.slot != UISequenceRef::INVALID_SLOT)
    {
        owner->appendSlotToSequence(slot, subSeq.slot);
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::append(UISequenceBuilder&& subSeq)
{
    return append(subSeq.build());
}

template <typename T> inline UISequenceBuilder& UISequenceBuilder::join(UIPropertyAnimation<T> anim)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->joinSlotToSequence(slot, owner->allocateSlot(std::move(anim), false, false));
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::join(UIDelayAnimation anim)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->joinSlotToSequence(slot, owner->allocateSlot(std::move(anim), false, false));
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::join(UICallbackAnimation anim)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->joinSlotToSequence(slot, owner->allocateSlot(std::move(anim), false, false));
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::join(UISequenceRef subSeq)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT && subSeq.slot != UISequenceRef::INVALID_SLOT)
    {
        owner->joinSlotToSequence(slot, subSeq.slot);
    }
    return *this;
}

inline UISequenceBuilder& UISequenceBuilder::join(UISequenceBuilder&& subSeq)
{
    return join(subSeq.build());
}

inline UISequenceBuilder& UISequenceBuilder::repeat(UIRepeatMode mode, int count)
{
    if (owner != nullptr && slot != UISequenceRef::INVALID_SLOT)
    {
        owner->setSequenceRepeat(slot, mode, count);
    }
    return *this;
}

inline UIAnimationHandle UISequenceBuilder::start()
{
    if (owner == nullptr || slot == UISequenceRef::INVALID_SLOT)
    {
        return UIAnimationHandle();
    }
    ownsSlot = false;
    const uint8_t startedSlot = slot;
    slot = UISequenceRef::INVALID_SLOT;
    return owner->startSequenceSlot(startedSlot);
}
