// @limnixz

import { useCallback, useEffect, useMemo, useReducer, useRef, useState } from "react";
import { invoke } from "@tauri-apps/api/core";
import { listen } from "@tauri-apps/api/event";
import { openPath, openUrl } from "@tauri-apps/plugin-opener";
import { enableClickThrough } from "./utils/clickThrough";
import { Sidebar, Tab, Search, Explorer, Notifications } from "./Components";
import { GamePicker } from "./Components/GamePicker";
import { games } from "./utils/games";
import { externalTabs } from "./utils/tabs";
import { allTabs, initialTabState, isOpenInGroup, tabReducer, visibleOpenIds } from "./utils/tabState";
import { searchIndex } from "./utils/searchIndex";
import { bindings, checkVersion, importConfig, readAll, resetAll, send, subscribe } from "./utils/backend";
import { notify } from "./utils/notifications";
import { checkForUpdate, repoUrl } from "./utils/update";
import "./App.css";

const same = (a, b) =>
  a === b || (Array.isArray(a) && Array.isArray(b) && a.length === b.length && a.every((item, index) => item === b[index]));

function App() {
  const [state, dispatch] = useReducer(tabReducer, initialTabState);
  const [values, setValues] = useState({});
  const [explorerOpen, setExplorerOpen] = useState(false);
  const [focusRequest, setFocusRequest] = useState(null);
  const configPicker = useRef(null);
  useEffect(() => {
    if (!focusRequest) return;
    const timer = setTimeout(() => setFocusRequest(null), 2500);
    return () => clearTimeout(timer);
  }, [focusRequest]);
  const touched = useRef({});
  const setValue = useCallback((key, value) => {
    const binding = bindings[key];
    if (binding) {
      touched.current[key] = Date.now();
      send(binding.feature, binding.field, binding.invert ? !value : value);
    }
    setValues((current) => ({ ...current, [key]: value }));
  }, []);

  const applySnapshot = useCallback((data, force = false) => {
    const now = Date.now();
    setValues((current) => {
      let next = current;
      for (const [key, { feature, field, invert }] of Object.entries(bindings)) {
        const stored = data[feature]?.[field];
        const value = invert && typeof stored === "boolean" ? !stored : stored;
        if (value === undefined || same(value, current[key])) continue;
        if (!force && now - (touched.current[key] ?? 0) < 1000) continue;
        if (next === current) next = { ...current };
        next[key] = value;
      }
      return next;
    });
  }, []);

  useEffect(() => subscribe(applySnapshot), [applySnapshot]);

  // version check: warn once per roblox version when the offsets were dumped from another one
  useEffect(() => {
    let warned = "";
    const check = async () => {
      try {
        const { roblox, offsets, match } = await checkVersion();
        if (match === false && roblox !== warned) {
          warned = roblox;
          notify({
            title: "roblox version changed",
            message: `Roblox is ${roblox} but the offsets are for ${offsets}. Dump new offsets and rebuild, or ESP and aimbot may not work.`,
            error: "offsets out of date",
            duration: 12000,
          });
        }
      } catch {
        // backend not ready yet
      }
    };
    check();
    const timer = setInterval(check, 30000);
    return () => clearInterval(timer);
  }, []);

  // update check: once at startup, tell the user when github has a newer build
  useEffect(() => {
    checkForUpdate()
      .then(({ behind }) => {
        if (behind)
          notify({
            title: "update available",
            message: "A newer build of Seraph is on GitHub. Open the repo to download and rebuild it.",
            duration: 10000,
          });
      })
      .catch(() => {});
  }, []);

  const handleConfigFile = async (event) => {
    const file = event.currentTarget.files?.[0];
    event.currentTarget.value = "";
    if (!file) return;
    if (!/\.(json|jsonc)$/i.test(file.name)) {
      notify({
        title: "config import failed",
        message: "Choose a .json or .jsonc file.",
        error: "Choose a .json or .jsonc file.",
      });
      return;
    }

    try {
      await importConfig(await file.text());
      notify({ title: "config imported", message: `${file.name} is now the active config.` });
    } catch (error) {
      notify({
        title: "config import failed",
        message: error instanceof Error ? error.message : String(error),
        error,
      });
    }
  };

  const handleAction = useCallback(async (id) => {
    if (id === "testNotification") {
      notify({ title: "test notification", message: "this is what a notification looks like" });
      return;
    }
    if (id === "showConfig") {
      try {
        await openPath(await invoke("external_config_directory"));
      } catch (error) {
        notify({
          title: "could not open config folder",
          message: error instanceof Error ? error.message : String(error),
          error,
        });
      }
      return;
    }
    if (id === "importConfig") {
      configPicker.current?.click();
      return;
    }
    if (id === "changeGame") {
      setUiOpen(false);
      setPickerOpen(true);
      return;
    }
    if (id === "openGithub") {
      try {
        await openUrl(repoUrl);
      } catch (error) {
        notify({ title: "could not open GitHub", message: error instanceof Error ? error.message : String(error), error });
      }
      return;
    }
    if (id === "checkUpdate") {
      try {
        const { behind } = await checkForUpdate();
        notify(
          behind
            ? { title: "update available", message: "A newer build of Seraph is on GitHub. Open the repo to download and rebuild it.", duration: 10000 }
            : { title: "up to date", message: "You are on the latest build of Seraph." }
        );
      } catch (error) {
        notify({ title: "update check failed", message: error instanceof Error ? error.message : String(error), error });
      }
      return;
    }
    if (id !== "resetSettings") return;
    touched.current = {};
    try {
      await resetAll();
      applySnapshot(await readAll(), true);
      notify({ title: "settings restored", message: "All settings are back to their defaults." });
    } catch (error) {
      notify({
        title: "settings reset failed",
        message: error instanceof Error ? error.message : String(error),
        error,
      });
    }
  }, [applySnapshot]);
  const registry = useRef(new Map());
  const panelCloseRequest = useRef(null);
  const registerPanelCloseRequest = useCallback((handler) => {
    panelCloseRequest.current = handler;
  }, []);

  const activeTab = allTabs.find((tab) => tab.id === state.activeId) ?? null;
  const activeCategory = activeTab ? activeTab.category : state.mode;
  const searchOpen = state.activeId === "nav-search";
  const searchItems = useMemo(
    () => searchIndex.filter((entry) => entry.category === state.mode || entry.category === "global"),
    [state.mode],
  );

  const selectTab = (id) => {
    if (id === "nav-explorer") {
      setExplorerOpen((open) => !open);
      dispatch({ type: "closeSearch" });
      return;
    }
    dispatch({ type: id === "nav-search" ? "toggleSearch" : "select", id });
  };
  const goToSearchEntry = (entry) => {
    if (entry.featureId) {
      setFocusRequest({ tabId: entry.tabId, featureId: entry.featureId, parentId: entry.parentId, nonce: Date.now() });
    }
    selectTab(entry.tabId);
  };
  const selectOnlyTab = (id) => dispatch({ type: "selectOnly", id });
  const activatePanelTab = (id) => dispatch({ type: "activate", id });
  const closePanelTab = (id) => dispatch({ type: "close", id });
  // the menu window opens with right shift or the S button on the left, and closes with the red / yellow buttons
  const [uiOpen, setUiOpen] = useState(false);
  // game picker: asked at every launch, and from settings
  const [pickerOpen, setPickerOpen] = useState(true);
  const [game, setGame] = useState("universal");
  const pickGame = (id) => {
    setGame(id);
    setPickerOpen(false);
    const picked = games.find((entry) => entry.id === id);
    notify({ title: `playing ${picked?.name ?? id}`, message: "Press Right Shift or the S button to open the menu." });
    send("gamemode", "selected", id); // not "game": that name is the game info route
  };
  const hideUi = () => setUiOpen(false);
  useEffect(() => {
    let stop;
    let stopped = false;
    listen("seraph-toggle-ui", () => setUiOpen((open) => !open)).then((unlisten) => {
      if (stopped) unlisten();
      else stop = unlisten;
    });
    return () => {
      stopped = true;
      stop?.();
    };
  }, []);

  // sidebar and panel are one window now: always keep a page open
  useEffect(() => {
    if (!state.activeId) dispatch({ type: "ensureOpen", id: externalTabs[0].id });
  }, [state.activeId]);
  const toggleMultiTab = (id) => {
    if (panelCloseRequest.current && isOpenInGroup(state, id)) {
      panelCloseRequest.current(id);
      return;
    }
    dispatch({ type: "toggleMulti", id });
  };

  const openedTabIds = visibleOpenIds(state);
  const activeTabIsVisible = activeTab && (activeTab.category === state.mode || activeTab.category === "global");
  const displayedTabIds = openedTabIds.includes(activeTab?.id)
    ? openedTabIds
    : activeTabIsVisible ? [...openedTabIds, activeTab.id] : openedTabIds;
  const displayedTabs = displayedTabIds
    .map((id) => allTabs.find((tab) => tab.id === id))
    .filter((tab) => tab && tab.id !== "nav-search");

  useEffect(() => {
    const stopRects = enableClickThrough();
    let cursor = "default";
    let hovered = null;
    let stopHover = null;
    let stopOutside = null;
    let stopped = false;
    const setCursor = (next) => {
      if (next === cursor) return;
      cursor = next;
      invoke("set_pointer", { cursor: next }).catch((error) => console.error("cursor update failed", error));
    };
    const syncCursorAt = (target) => {
      const solid = target instanceof Element ? target.closest("[data-solid]") : null;
      if (!solid) {
        setCursor("default");
        return;
      }
      const style = getComputedStyle(target).cursor;
      setCursor(style.includes("resize") ? "resize" : style);
    };
    const setHovered = (next, x, y) => {
      if (next === hovered) return;
      const old = [];
      const current = [];
      for (let node = hovered; node; node = node.parentElement) old.push(node);
      for (let node = next; node; node = node.parentElement) current.push(node);
      old.filter((node) => !current.includes(node)).forEach((node) => node.removeAttribute("data-hover"));
      current.filter((node) => !old.includes(node)).forEach((node) => node.setAttribute("data-hover", ""));
      hovered?.dispatchEvent(new MouseEvent("mouseout", { bubbles: true, relatedTarget: next, clientX: x, clientY: y }));
      next?.dispatchEvent(new MouseEvent("mouseover", { bubbles: true, relatedTarget: hovered, clientX: x, clientY: y }));
      hovered = next;
    };
    listen("seraph-hover", ({ payload: [x, y] }) => {
      const found = x < 0 ? null : document.elementFromPoint(x, y);
      const target = found?.closest("[data-solid]") ? found : null;
      setHovered(target, x, y);
      syncCursorAt(target);
    }).then((stop) => {
      if (stopped) stop();
      else stopHover = stop;
    });
    listen("seraph-outside-ui", () => setHovered(null, -1, -1)).then((stop) => {
      if (stopped) stop();
      else stopOutside = stop;
    });
    const syncCursor = (event) => {
      const target = event.target instanceof Element ? event.target : null;
      syncCursorAt(target);
    };
    const resetCursor = () => {
      setCursor("default");
    };
    const textField = (element) =>
      element instanceof HTMLTextAreaElement ||
      (element instanceof HTMLInputElement && !["button", "checkbox", "file", "image", "radio", "range", "reset", "submit"].includes(element.type));
    let timer;
    const syncTextInput = () => {
      clearTimeout(timer);
      timer = setTimeout(() => invoke("set_text_input", { active: textField(document.activeElement) }), 0);
    };
    const captureMouse = () => invoke("set_mouse_capture", { active: true });
    const releaseMouse = () => {
      invoke("set_mouse_capture", { active: false });
      if (!textField(document.activeElement)) {
        clearTimeout(timer);
        invoke("set_text_input", { active: false });
      }
    };
    const loseFocus = () => {
      releaseMouse();
    };
    document.addEventListener("focusin", syncTextInput);
    document.addEventListener("focusout", syncTextInput);
    document.addEventListener("pointermove", syncCursor, true);
    document.addEventListener("pointerover", syncCursor, true);
    document.addEventListener("pointerdown", captureMouse, true);
    document.addEventListener("pointerup", releaseMouse, true);
    document.addEventListener("pointercancel", releaseMouse, true);
    window.addEventListener("blur", loseFocus);
    return () => {
      stopped = true;
      stopHover?.();
      stopOutside?.();
      setHovered(null, -1, -1);
      stopRects();
      clearTimeout(timer);
      document.removeEventListener("focusin", syncTextInput);
      document.removeEventListener("focusout", syncTextInput);
      document.removeEventListener("pointermove", syncCursor, true);
      document.removeEventListener("pointerover", syncCursor, true);
      document.removeEventListener("pointerdown", captureMouse, true);
      document.removeEventListener("pointerup", releaseMouse, true);
      document.removeEventListener("pointercancel", releaseMouse, true);
      window.removeEventListener("blur", loseFocus);
      invoke("set_text_input", { active: false });
      resetCursor();
      releaseMouse();
    };
  }, []);

  useEffect(() => {
    let stopped = false;
    let unlistenAlt;
    let unlistenOutside;
    let unlistenClick;
    let previousPress = 0;
    listen("seraph-left-alt", () => {
      const now = performance.now();
      if (now - previousPress <= 400) {
        previousPress = 0;
        dispatch({ type: "toggleSearch" });
      } else {
        previousPress = now;
      }
    }).then((stop) => {
      if (stopped) stop();
      else unlistenAlt = stop;
    });
    listen("seraph-outside-ui", () => {
      invoke("set_pointer", { cursor: "default" });
      previousPress = 0;
    }).then((stop) => {
      if (stopped) stop();
      else unlistenOutside = stop;
    });
    listen("seraph-outside-click", () => {
      document.dispatchEvent(new CustomEvent("seraph-outside-click"));
    }).then((stop) => {
      if (stopped) stop();
      else unlistenClick = stop;
    });
    return () => {
      stopped = true;
      unlistenAlt?.();
      unlistenOutside?.();
      unlistenClick?.();
    };
  }, []);

  return (
    <main className="flex flex-col w-dvw h-dvh" onContextMenu={(event) => event.preventDefault()}>
      <div className="flex flex-1 min-h-0 items-center pl-4">
        <button
          type="button"
          data-solid={uiOpen || pickerOpen ? undefined : ""}
          aria-label="Open Seraph"
          onClick={() => setUiOpen(true)}
          className={`glass grid size-11 cursor-pointer place-items-center rounded-full border border-stroke bg-toolbar text-lg font-semibold text-text-white transition-[opacity,transform] duration-200 hover:bg-hover ${
            uiOpen || pickerOpen ? "pointer-events-none scale-90 opacity-0" : "opacity-100"
          }`}
        >
          S
        </button>
      </div>
      <Tab
        sidebar={
          <Sidebar
            embedded
            registry={registry.current}
            value={state.activeId}
            onChange={selectTab}
            onContextTab={toggleMultiTab}
            onCommandTab={selectOnlyTab}
            selectedIds={explorerOpen ? [...openedTabIds, "nav-explorer"] : openedTabIds}
            tabs={externalTabs}
          />
        }
        registry={registry.current}
        onRegisterCloseTab={registerPanelCloseRequest}
        onCloseTabStart={closePanelTab}
        mode={state.mode}
        open={uiOpen && !searchOpen && !pickerOpen}
        category={activeCategory}
        title={activeTab?.tooltip?.toLowerCase()}
        onClose={hideUi}
        tabs={displayedTabs}
        activeId={activeTab?.id}
        onSelectTab={activatePanelTab}
        values={values}
        onValueChange={setValue}
        onAction={handleAction}
        focus={focusRequest}
      />
      <Explorer registry={registry.current} open={explorerOpen} onClose={() => setExplorerOpen(false)} />
      <input
        ref={configPicker}
        type="file"
        accept=".json,.jsonc,application/json"
        hidden
        onChange={handleConfigFile}
      />
      <Search
        open={searchOpen}
        items={searchItems}
        onSelect={goToSearchEntry}
        onDismiss={() => dispatch({ type: "closeSearch" })}
      />
      <GamePicker open={pickerOpen} current={game} onPick={pickGame} />
      <Notifications />
    </main>
  );
}

export default App;
