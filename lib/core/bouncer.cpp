#include "bouncer.h"

Bouncer::Bouncer(int areaW, int areaH, int size, int step, int startX, int startY)
    : maxX_(areaW - size), maxY_(areaH - size), step_(step), x_(startX), y_(startY), dx_(step), dy_(step) {}

Hit Bouncer::step() {
  bool hitX = false, hitY = false;
  x_ += dx_;
  if (x_ >= maxX_) { x_ = maxX_; dx_ = -step_; hitX = true; }
  else if (x_ <= 0) { x_ = 0; dx_ = step_; hitX = true; }
  y_ += dy_;
  if (y_ >= maxY_) { y_ = maxY_; dy_ = -step_; hitY = true; }
  else if (y_ <= 0) { y_ = 0; dy_ = step_; hitY = true; }
  if (hitX && hitY) return Hit::Corner;
  return (hitX || hitY) ? Hit::Wall : Hit::None;
}

int Bouncer::x() const { return x_; }

int Bouncer::y() const { return y_; }
