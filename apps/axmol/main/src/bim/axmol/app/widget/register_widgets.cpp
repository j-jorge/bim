// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/app/widget/register_widgets.hpp>

#include <bim/axmol/app/widget/feature_deck.hpp>

#include <bim/axmol/widget/context.hpp>
#include <bim/axmol/widget/dynamic_factory.impl.hpp>

#include <bim/axmol/style/apply_display.hpp>
#include <bim/axmol/style/cache.hpp>

void bim::axmol::app::register_widgets(
    bim::axmol::widget::dynamic_factory& factory)
{
#define register_type(type) factory.register_widget<type>(#type);

  register_type(bim::axmol::app::feature_deck);

#undef register_type
}

void bim::axmol::app::register_widgets(
    bim::axmol::widget::dynamic_factory& factory,
    const animation_bindings& anim_bindings)
{}
