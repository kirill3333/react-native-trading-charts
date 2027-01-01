export const basicDrawings = [
  { id: 'Ruler', title: 'Ruler', hint: 'Measure price, time and bars' },
  { id: 'Segment', title: 'Segment', hint: 'Connect two points' },
  { id: 'Ray', title: 'Ray', hint: 'Extend a line past the second point' },
  { id: 'Vertical', title: 'Vertical line', hint: 'Mark a time' },
  { id: 'Horizontal', title: 'Horizontal line', hint: 'Mark a price' },
  { id: 'Zone', title: 'Zone', hint: 'Highlight a time and price range' },
] as const;

export const riskDrawing = {
  id: 'risk',
  title: 'Risk / Reward',
  hint: 'Set an entry and a stop',
} as const;

export const drawingMenu = [...basicDrawings, riskDrawing] as const;
