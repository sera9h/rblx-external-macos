// @limnixz
import { externalTabs, globalTabs, withoutDividers } from "./tabs";

export const allTabs = [
  ...withoutDividers(externalTabs).map((tab) => ({ ...tab, category: "external" })),
  ...withoutDividers(globalTabs).map((tab) => ({ ...tab, category: "global" })),
];

export const initialTabState = {
  mode: "external",
  activeId: null,
  searchReturnId: null,
  selectedByMode: { external: null },
  open: { external: [] },
};

const findTab = (id) => allTabs.find((tab) => tab.id === id) ?? null;

export const visibleOpenIds = (state) => state.open[state.mode];

const openIdsFor = (state) => {
  const stored = state.open[state.mode];
  return state.activeId && findTab(state.activeId) && !stored.includes(state.activeId)
    ? [...stored, state.activeId]
    : stored;
};

export const isOpenInGroup = (state, id) => Boolean(findTab(id)) && openIdsFor(state).includes(id);

const activate = (state, id) => {
  const tab = findTab(id);
  if (!tab) return { ...state, activeId: null };
  return {
    ...state,
    activeId: tab.id,
    selectedByMode: { ...state.selectedByMode, [state.mode]: tab.id },
  };
};

const deselect = (state) => ({
  ...state,
  activeId: null,
  selectedByMode: findTab(state.activeId)
    ? { ...state.selectedByMode, [state.mode]: null }
    : state.selectedByMode,
});

const activateLastOrDeselect = (state) => {
  const remaining = visibleOpenIds(state);
  return remaining.length ? activate(state, remaining[remaining.length - 1]) : deselect(state);
};

const closeTab = (state, id) => {
  if (!findTab(id)) return state;
  const next = {
    ...state,
    open: { ...state.open, [state.mode]: state.open[state.mode].filter((tabId) => tabId !== id) },
  };
  return state.activeId === id ? activateLastOrDeselect(next) : next;
};

const selectTab = (state, id) => {
  if (id == null) return deselect(state);
  if (!findTab(id)) return state;
  if (id === state.activeId) return closeTab(state, id);
  const next = visibleOpenIds(state).includes(id)
    ? state
    : { ...state, open: { ...state.open, [state.mode]: [id] } };
  return { ...activate(next, id), searchReturnId: null };
};

const toggleSearch = (state) => {
  if (state.activeId === "nav-search") {
    const returnTab = findTab(state.searchReturnId);
    return {
      ...state,
      activeId: returnTab && (returnTab.category === state.mode || returnTab.category === "global") ? returnTab.id : null,
      searchReturnId: null,
    };
  }
  return { ...state, searchReturnId: state.activeId, activeId: "nav-search" };
};

const closeSearch = (state) => {
  if (state.activeId !== "nav-search") return state;
  const returnTab = findTab(state.searchReturnId);
  return {
    ...state,
    activeId: returnTab && (returnTab.category === state.mode || returnTab.category === "global") ? returnTab.id : null,
    searchReturnId: null,
  };
};

const selectOnlyTab = (state, id) => {
  if (!findTab(id)) return state;
  return { ...activate({ ...state, open: { ...state.open, [state.mode]: [id] } }, id), searchReturnId: null };
};

const toggleMultiTab = (state, id) => {
  if (!findTab(id)) return state;
  const current = openIdsFor(state);
  if (current.includes(id)) {
    const next = { ...state, open: { ...state.open, [state.mode]: current.filter((tabId) => tabId !== id) } };
    return state.activeId === id ? activateLastOrDeselect(next) : next;
  }
  return { ...activate({ ...state, open: { ...state.open, [state.mode]: [...current, id] } }, id), searchReturnId: null };
};

const changeMode = (state, mode) => {
  const next = { ...state, mode };
  return { ...next, activeId: findTab(state.selectedByMode[mode])?.id ?? null };
};

const closeAll = (state) => ({
  ...state,
  open: { ...state.open, [state.mode]: [] },
  selectedByMode: { ...state.selectedByMode, [state.mode]: null },
  activeId: null,
});

export function tabReducer(state, action) {
  switch (action.type) {
    case "select":
      return selectTab(state, action.id);
    case "ensureOpen":
      // open a default page only if nothing is shown (safe to dispatch twice)
      return state.activeId ? state : selectTab(state, action.id);
    case "toggleSearch":
      return toggleSearch(state);
    case "closeSearch":
      return closeSearch(state);
    case "selectOnly":
      return selectOnlyTab(state, action.id);
    case "toggleMulti":
      return toggleMultiTab(state, action.id);
    case "activate":
      return activate(state, action.id);
    case "close":
      return closeTab(state, action.id);
    case "closeAll":
      return closeAll(state);
    case "changeMode":
      return { ...changeMode(state, action.mode), searchReturnId: null };
    default:
      return state;
  }
}
