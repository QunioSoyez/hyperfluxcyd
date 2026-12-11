#pragma once

// DVD-screensaver motion for a size x size card inside an areaW x areaH screen.
// Starts moving down-right by `step` px per axis. A step that reaches or passes an edge
// stops at the edge and reverses that axis: one axis = Wall, both in the same step = Corner.
enum class Hit { None, Wall, Corner };

class Bouncer {
 public:
  Bouncer(int areaW, int areaH, int size, int step, int startX, int startY);
  Hit step();
  int x() const;
  int y() const;

 private:
  int maxX_, maxY_, step_;
  int x_, y_, dx_, dy_;
};
