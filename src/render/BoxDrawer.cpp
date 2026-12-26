#include "render/BoxDrawer.h"

namespace fy {

BoxDrawer::BoxDrawer() : array_(GlVertexArray::make()), shape_(GlBuffer::make()), instances_(GlBuffer::make()) {
  // 單位立方體，每個頂點為位置與法線
  struct Face {
    float normal[3];
    float corners[4][3];
  };
  constexpr Face kFaces[] = {{{1, 0, 0}, {{1, 0, 1}, {1, 0, 0}, {1, 1, 0}, {1, 1, 1}}},  {{-1, 0, 0}, {{0, 0, 0}, {0, 0, 1}, {0, 1, 1}, {0, 1, 0}}},
                             {{0, 1, 0}, {{0, 1, 1}, {1, 1, 1}, {1, 1, 0}, {0, 1, 0}}},  {{0, -1, 0}, {{0, 0, 0}, {1, 0, 0}, {1, 0, 1}, {0, 0, 1}}},
                             {{0, 0, 1}, {{0, 0, 1}, {1, 0, 1}, {1, 1, 1}, {0, 1, 1}}},  {{0, 0, -1}, {{1, 0, 0}, {0, 0, 0}, {0, 1, 0}, {1, 1, 0}}}};
  std::vector<float> cube;
  for (const Face& f : kFaces)
    for (const int i : {0, 1, 2, 0, 2, 3}) {
      cube.insert(cube.end(), f.corners[i], f.corners[i] + 3);
      cube.insert(cube.end(), f.normal, f.normal + 3);
    }
  glBindVertexArray(array_.id());
  glBindBuffer(GL_ARRAY_BUFFER, shape_.id());
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(cube.size() * sizeof(float)), cube.data(), GL_STATIC_DRAW);
  for (GLuint i = 0; i < 2; i++) {
    glEnableVertexAttribArray(i);
    glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, 24, reinterpret_cast<void*>(std::size_t{i} * 12));
  }
  for (GLuint i = 2; i < 7; i++) {
    glEnableVertexAttribArray(i);
    glVertexAttribDivisor(i, 1);
  }
  glBindVertexArray(0);
}

void BoxDrawer::upload(std::initializer_list<const std::vector<BoxInstance>*> lists) const {
  std::size_t total = 0;
  for (const auto* l : lists) total += l->size();
  if (!total) return;
  glBindBuffer(GL_ARRAY_BUFFER, instances_.id());
  glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(total * sizeof(BoxInstance)), nullptr, GL_STREAM_DRAW);
  std::size_t offset = 0;
  for (const auto* l : lists) {
    if (l->empty()) continue;
    glBufferSubData(GL_ARRAY_BUFFER, static_cast<GLintptr>(offset * sizeof(BoxInstance)), static_cast<GLsizeiptr>(l->size() * sizeof(BoxInstance)), l->data());
    offset += l->size();
  }
}

void BoxDrawer::draw(const ShaderProgram& p, std::size_t first, std::size_t count) const {
  if (!count) return;
  p.use();
  glBindVertexArray(array_.id());
  glBindBuffer(GL_ARRAY_BUFFER, instances_.id());
  for (GLuint i = 0; i < 5; i++) glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, sizeof(BoxInstance), reinterpret_cast<void*>(first * sizeof(BoxInstance) + i * 16));
  glDrawArraysInstanced(GL_TRIANGLES, 0, 36, static_cast<GLsizei>(count));
}

}  // namespace fy
