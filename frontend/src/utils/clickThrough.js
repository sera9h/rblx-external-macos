// @limnixz
import { invoke } from "@tauri-apps/api/core";

export function enableClickThrough(selector = "[data-solid]") {
  let frame = 0;
  let lastKey = "";

  const collectRects = () =>
    [...document.querySelectorAll(selector)]
      .filter((element) => !element.parentElement?.closest(selector) && getComputedStyle(element).pointerEvents !== "none")
      .map((element) => {
        const { left, top, width, height } = element.getBoundingClientRect();
        return [left, top, width, height];
      });

  const tick = () => {
    const rects = collectRects();
    const key = JSON.stringify(rects);
    if (key !== lastKey) {
      lastKey = key;
      invoke("set_hit_rects", { rects });
    }
    frame = requestAnimationFrame(tick);
  };

  const wake = () => {
    if (!frame) frame = requestAnimationFrame(tick);
  };

  const mutationObserver = new MutationObserver(wake);
  mutationObserver.observe(document.body, {
    childList: true,
    subtree: true,
    attributes: true,
    attributeFilter: ["style", "class", "data-solid"],
  });

  const wakeEvents = ["animationstart", "animationend", "transitionrun", "transitionend"];
  wakeEvents.forEach((name) => document.addEventListener(name, wake, true));
  window.addEventListener("resize", wake);
  document.fonts?.ready.then(wake);
  const intervalId = setInterval(wake, 1000);

  wake();

  return () => {
    cancelAnimationFrame(frame);
    clearInterval(intervalId);
    mutationObserver.disconnect();
    wakeEvents.forEach((name) => document.removeEventListener(name, wake, true));
    window.removeEventListener("resize", wake);
  };
}
