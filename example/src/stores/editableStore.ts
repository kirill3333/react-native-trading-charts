import { createContext, useContext } from 'react';
import {
  createStore,
  useStore,
  type StateCreator,
  type StoreApi,
} from 'zustand';

// A settings sheet gets its own store, including actions bound to its own
// setter. Components outside the sheet always read the committed store.
export function editableStore<T extends object>(
  initialize: StateCreator<T>,
  values: (state: T) => Partial<T>
) {
  const committed = createStore(initialize);
  const Context = createContext<StoreApi<T>>(committed);
  function useScopedStore(): T;
  function useScopedStore<U>(select: (state: T) => U): U;
  function useScopedStore<U>(select?: (state: T) => U) {
    const store = useContext(Context);
    return useStore<StoreApi<T>, U | T>(store, select ?? ((state: T) => state));
  }

  function begin() {
    const draft = createStore(initialize);
    draft.setState(values(committed.getState()));
    return { draft, apply: () => committed.setState(values(draft.getState())) };
  }
  return { Context, begin, useStore: Object.assign(useScopedStore, committed) };
}
