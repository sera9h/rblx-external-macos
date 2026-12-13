// @limnixz
import { useSyncExternalStore } from "react";

let items = [];
let nextId = 1;
const listeners = new Set();

const emit = () => listeners.forEach((listener) => listener());

const subscribe = (listener) => {
  listeners.add(listener);
  return () => listeners.delete(listener);
};

const getSnapshot = () => items;

export function notify({ title, message, duration = 4000, error }) {
  const id = nextId++;
  const errorText = error instanceof Error ? error.message || error.stack : error;
  items = [...items, { id, title, message, duration, error: errorText, leaving: false }];
  emit();
  return id;
}

export function dismissNotification(id) {
  if (!items.some((item) => item.id === id && !item.leaving)) return;
  items = items.map((item) => (item.id === id ? { ...item, leaving: true } : item));
  emit();
  setTimeout(() => {
    items = items.filter((item) => item.id !== id);
    emit();
  }, 300);
}

export const useNotifications = () => useSyncExternalStore(subscribe, getSnapshot);

if (import.meta.env.DEV) window.notify = notify;
