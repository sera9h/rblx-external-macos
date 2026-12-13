// @limnixz
export const panelCollisionGap = 8;
export const panelEdgePadding = 16;

const near = (a, size, b, bSize) => a < b + bSize + panelCollisionGap && a + size > b - panelCollisionGap;

const stop = (next, from, size, low, high) => {
  if (next > from && from + size <= low && next + size > low) return Math.min(next, low - size);
  if (next < from && from >= high && next < high) return Math.max(next, high);
  return next;
};

export function resolvePanelPosition(start, want, width, height, rects) {
  const maxX = Math.max(panelEdgePadding, window.innerWidth - width - panelEdgePadding);
  const maxY = Math.max(panelEdgePadding, window.innerHeight - height - panelEdgePadding);
  let x = Math.max(panelEdgePadding, Math.min(maxX, want.x));
  let y = Math.max(panelEdgePadding, Math.min(maxY, want.y));
  for (const rect of rects) {
    if (near(start.y, height, rect.y, rect.height)) {
      x = stop(x, start.x, width, rect.x - panelCollisionGap, rect.x + rect.width + panelCollisionGap);
    }
  }
  for (const rect of rects) {
    if (near(x, width, rect.x, rect.width)) {
      y = stop(y, start.y, height, rect.y - panelCollisionGap, rect.y + rect.height + panelCollisionGap);
    }
  }
  return {
    x: Math.max(panelEdgePadding, Math.min(maxX, x)),
    y: Math.max(panelEdgePadding, Math.min(maxY, y)),
  };
}

export function pushPanels(sourceId, registry) {
  const queue = [registry.get(sourceId)];
  while (queue[0]) {
    const current = queue.shift();
    const source = current.rect();
    for (const entry of registry.values()) {
      if (entry === current) continue;
      const other = entry.rect();
      const toRight = source.x + source.width + panelCollisionGap - other.x;
      const toLeft = other.x + other.width + panelCollisionGap - source.x;
      const toDown = source.y + source.height + panelCollisionGap - other.y;
      const toUp = other.y + other.height + panelCollisionGap - source.y;
      if (toRight <= 0 || toLeft <= 0 || toDown <= 0 || toUp <= 0) continue;
      const isBelow = other.y > source.y;
      const isRight = other.x > source.x;
      const sideways = () => entry.shiftX?.(isRight ? toRight : -toLeft) ?? 0;
      const down = () => (isBelow ? entry.shift?.(toDown) ?? 0 : 0);
      const preferDown = isBelow && toDown <= (isRight ? toRight : toLeft);
      const moved = preferDown ? down() || sideways() : sideways() || down();
      if (moved) queue.push(entry);
    }
  }
}
