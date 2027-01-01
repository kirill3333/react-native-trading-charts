import {
  TradingCharts,
  type PriceLineInteractionEvent,
} from 'react-native-trading-charts';

// Call only after the user confirms the preview.
export async function acceptLevel(
  chartId: string,
  proposal: PriceLineInteractionEvent
) {
  const levels = await TradingCharts.getPriceLines(chartId);
  const saved = levels.find((line) => line.id === proposal.id);
  if (!saved || saved.price !== proposal.price) return false;
  TradingCharts.setPriceLine(chartId, {
    ...saved,
    price: proposal.proposedPrice,
  });
  return true;
}
