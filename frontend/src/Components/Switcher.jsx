// @limnixz
import { useEffect, useLayoutEffect, useRef, useState } from "react";
import { IconChevronDown } from "@tabler/icons-react";
import { useFixedPanel } from "../utils/usePanel";

const defaultOptions = ["external", "executor"];

export function Switcher({ options = defaultOptions, disabledOptions = [], value, onChange, registry }) {
  const [innerValue, setInnerValue] = useState(options[0]);
  const currentValue = value ?? innerValue;

  const containerRef = useRef(null);
  const toggleHideTimer = useRef(null);
  useFixedPanel(registry, "switcher", containerRef);
  const optionRefs = useRef({});
  const isFirstRender = useRef(true);

  const [pillBox, setPillBox] = useState({ left: 0, top: 0, width: 0, height: 0 });
  const [canAnimate, setCanAnimate] = useState(false);
  const [squishKey, setSquishKey] = useState(0);
  const [switcherVisible, setSwitcherVisible] = useState(true);
  const [panelAnimating, setPanelAnimating] = useState(false);
  const [switcherInteractive, setSwitcherInteractive] = useState(true);
  const [showToggle, setShowToggle] = useState(false);
  const [toggleHasShown, setToggleHasShown] = useState(false);

  useEffect(() => () => clearTimeout(toggleHideTimer.current), []);

  useLayoutEffect(() => {
    const element = optionRefs.current[currentValue];
    const container = containerRef.current;
    if (!element || !container) return;

    const measurePill = () => {
      setPillBox({
        left: element.offsetLeft,
        top: element.offsetTop,
        width: element.offsetWidth,
        height: element.offsetHeight,
      });
    };

    measurePill();
    const rafId = requestAnimationFrame(() => setCanAnimate(true));

    const observer = new ResizeObserver(measurePill);
    observer.observe(container);
    observer.observe(element);
    document.fonts?.ready.then(measurePill);

    return () => {
      cancelAnimationFrame(rafId);
      observer.disconnect();
    };
  }, [currentValue, options]);

  useEffect(() => {
    if (isFirstRender.current) {
      isFirstRender.current = false;
      return;
    }
    setSquishKey((prev) => prev + 1);
  }, [currentValue]);

  const selectOption = (option) => {
    if (disabledOptions.includes(option)) return;
    if (value === undefined) setInnerValue(option);
    onChange?.(option);
  };

  const toggleSwitcher = () => {
    const nextVisible = !switcherVisible;
    const container = containerRef.current;
    if (!nextVisible && container) {
      container.style.setProperty("--switcher-width", `${container.getBoundingClientRect().width}px`);
    } else if (nextVisible && container) {
      const bottomGap = window.innerHeight - container.getBoundingClientRect().bottom;
      container.style.setProperty("--switcher-rise-distance", `${Math.max(0, bottomGap)}px`);
    }
    setSwitcherInteractive(false);
    setPanelAnimating(true);
    setSwitcherVisible(nextVisible);
  };

  const finishPanelAnimation = (event) => {
    if (event.target !== event.currentTarget) return;
    setPanelAnimating(false);
    if (switcherVisible) setSwitcherInteractive(true);
  };

  return (
    <div
      className="relative flex flex-col items-center"
      onMouseEnter={() => {
        clearTimeout(toggleHideTimer.current);
        setShowToggle(true);
        setToggleHasShown(true);
      }}
      onMouseLeave={() => {
        toggleHideTimer.current = window.setTimeout(() => setShowToggle(false), 180);
      }}
    >
      <button
        data-solid
        type="button"
        aria-label={switcherVisible ? "Hide mode switcher" : "Show mode switcher"}
        aria-expanded={switcherVisible}
        onClick={toggleSwitcher}
        tabIndex={switcherVisible && !showToggle ? -1 : 0}
        className={`switcher-toggle absolute bottom-full left-1/2 mb-2 flex items-center justify-center glass rounded-full border border-stroke bg-toolbar px-[0.75rem] py-[0.3125rem] text-text-white cursor-pointer ${
          showToggle || !switcherVisible
            ? "switcher-toggle-in pointer-events-auto"
            : toggleHasShown
              ? "switcher-toggle-out pointer-events-none"
              : "switcher-toggle-hidden"
        }`}
      >
        <IconChevronDown
          size="1.125rem"
          stroke={1.8}
          className={`transition-transform duration-175 ease-out ${switcherVisible ? "" : "rotate-180"}`}
        />
      </button>
      <div
        ref={containerRef}
        data-solid={switcherInteractive ? "" : undefined}
        aria-hidden={!switcherVisible}
        inert={!switcherVisible}
        onAnimationEnd={finishPanelAnimation}
        className={`relative flex flex-nowrap max-w-full h-fit items-center justify-center gap-2 glass rounded-full border border-stroke bg-toolbar px-3 py-2.5 overflow-hidden ${
          switcherVisible
            ? panelAnimating ? "switcher-panel-in" : "switcher-panel-visible"
            : panelAnimating ? "switcher-panel-out pointer-events-none" : "switcher-panel-hidden pointer-events-none"
        }`}
      >
        <div
          className={`absolute top-0 left-0 pointer-events-none ${
            canAnimate && !panelAnimating
              ? "transition-[transform,width,height] duration-350 ease-[cubic-bezier(0.22,1,0.36,1)]"
              : ""
          }`}
          style={{
            width: pillBox.width,
            height: pillBox.height,
            transform: `translate(${pillBox.left}px, ${pillBox.top}px)`,
          }}
        >
          <div
            key={squishKey}
            className={`w-full h-full rounded-2xl bg-tb-button ${
              squishKey > 0 ? "animate-switch" : ""
            }`}
          />
        </div>

        {options.map((option) => {
          const disabled = disabledOptions.includes(option);
          return (
            <button
              key={option}
              ref={(element) => (optionRefs.current[option] = element)}
              type="button"
              disabled={disabled}
              onClick={() => selectOption(option)}
              className={`relative z-10 h-7.5 w-fit shrink-0 rounded-2xl px-3 py-0 text-base whitespace-nowrap transition-colors duration-250 ease-slow ${
                disabled
                  ? "cursor-not-allowed text-text-white/30"
                  : option === currentValue
                    ? "cursor-pointer text-text-black"
                    : "cursor-pointer text-text-white hover:bg-hover"
              }`}
            >
              {option}
            </button>
          );
        })}
      </div>
    </div>
  );
}
