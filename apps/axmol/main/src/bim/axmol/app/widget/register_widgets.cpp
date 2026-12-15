// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/app/widget/register_widgets.hpp>

#include <bim/axmol/app/widget/arena.hpp>
#include <bim/axmol/app/widget/feature_deck.hpp>

#include <bim/axmol/widget/context.hpp>
#include <bim/axmol/widget/dynamic_factory.impl.hpp>

#include <bim/axmol/style/apply_display.hpp>
#include <bim/axmol/style/cache.hpp>

#include <iscool/log/log.hpp>
#include <iscool/log/nature/info.hpp>

void bim::axmol::app::register_widgets(
    bim::axmol::widget::dynamic_factory& factory)
{
  ic_log(iscool::log::nature::info(), "app", "register widgets");
#define register_type(type) factory.register_widget<type>(#type);

  register_type(bim::axmol::app::feature_deck);

#undef register_type
}

void bim::axmol::app::register_widgets(
    bim::axmol::widget::dynamic_factory& factory,
    const animation_bindings& anim_bindings)
{
  ic_log(iscool::log::nature::info(), "app",
         "register widgets with animations");

  factory.register_widget<arena>(
      "arena",
      [&](const bim::axmol::widget::context& c,
          const iscool::style::declaration& style)
          -> bim::axmol::ref_ptr<ax::Node>
        {
          const bim::axmol::ref_ptr<ax::Node> result(
              arena::create(c, style, anim_bindings));

          bim::axmol::style::apply_display(c.style_cache.get_display(style),
                                           *result);

          return result;
        });
}
