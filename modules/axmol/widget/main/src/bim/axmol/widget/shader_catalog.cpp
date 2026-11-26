// SPDX-License-Identifier: AGPL-3.0-only
#include <bim/axmol/widget/shader_catalog.hpp>

#include <axmol/renderer/Shaders.h>
#include <axmol/renderer/backend/ProgramManager.h>

bim::axmol::widget::shader_catalog::shader_catalog() = default;
bim::axmol::widget::shader_catalog::~shader_catalog() = default;

ax::backend::Program*
bim::axmol::widget::shader_catalog::find(const std::string& name) const
{
  const program_map::const_iterator it = m_programs.find(name);

  if (it == m_programs.end())
    return nullptr;

  return it->second;
}

void bim::axmol::widget::shader_catalog::load(const std::string& id,
                                              const std::string& resource_path)
{
  m_programs[id] = ax::backend::ProgramManager::getInstance()->loadProgram(
      ax::positionTextureColor_vert, resource_path,
      ax::VertexLayoutType::Sprite);
}
