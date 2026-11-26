// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <boost/unordered/unordered_flat_map.hpp>

#include <string>

namespace ax::backend
{
  class Program;
}

namespace bim::axmol::widget
{
  class shader_catalog
  {
  public:
    shader_catalog();
    ~shader_catalog();

    [[nodiscard]] ax::backend::Program* find(const std::string& name) const;

    void load(const std::string& id, const std::string& resource_path);

  private:
    using program_map =
        boost::unordered_flat_map<std::string, ax::backend::Program*>;

  private:
    program_map m_programs;
  };
}
