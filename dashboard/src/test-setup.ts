// jsdom has no layout, so it has no ResizeObserver. The Radix checkbox asks for one.
globalThis.ResizeObserver ??= class {
  observe() {}
  unobserve() {}
  disconnect() {}
}
