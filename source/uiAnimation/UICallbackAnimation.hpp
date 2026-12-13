/**
 * @file UICallbackAnimation.hpp
 * @brief One-shot animation that invokes a callback on its first tick.
 * @author Oles Gedz (olesgedz)
 */

#pragma once

#include "uiAnimation/UIAnimation.hpp"

#include <etl/delegate.h>

/**
 * @brief Runs a void callback delegate once, then completes.
 */
class UICallbackAnimation : public UIAnimation
{
  public:
    explicit UICallbackAnimation(etl::delegate<void()> f) : fn(f)
    {
    }

  protected:
    bool onUpdate(ae::q20_12_t) override
    {
        if (fn.is_valid())
        {
            fn();
        }
        return true;
    }

  private:
    etl::delegate<void()> fn;
};
