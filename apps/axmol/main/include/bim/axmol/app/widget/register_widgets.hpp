// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

namespace bim::axmol::widget
{
  class dynamic_factory;
}

namespace bim::axmol::app
{
  class animation_bindings;

  /**
   * Register all widgets from this library into the dynamic factory, such that
   * they can be instantiated from a style file.
   */
  void register_widgets(bim::axmol::widget::dynamic_factory& factory);
  void register_widgets(bim::axmol::widget::dynamic_factory& factory,
                        const animation_bindings& anim_bindings);
}
