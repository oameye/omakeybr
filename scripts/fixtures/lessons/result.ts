// The lessons need only key statistics and text types from @keybr/result.
export * from "@src/keybr-result/lib/keystats.ts";
export * from "@src/keybr-result/lib/texttype.ts";
export const ResultGroups = {};
// speedunit.ts pulls in react-intl, so its one function is repeated here.
export const speedToTime = (cpm: number): number => 60000 / cpm;
