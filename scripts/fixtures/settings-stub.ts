// Just enough of @keybr/settings for keyboard/lib/settings.ts to evaluate
// without React. The exporters never read a setting.
const prop = (...args: unknown[]) => ({ args });
export const itemProp = prop;
export const xitemProp = prop;
export const enumProp = prop;
export const booleanProp = prop;
export type Settings = unknown;
