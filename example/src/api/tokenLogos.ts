import { binanceHttp, requestData } from './http';

type AssetCatalog = {
  data: readonly { assetCode: string; logoUrl: string | null }[];
};

export async function fetchTokenLogos(signal?: AbortSignal) {
  const catalog = await requestData<AssetCatalog>(binanceHttp, 'Binance', {
    method: 'GET',
    url: 'https://www.binance.com/bapi/asset/v2/public/asset/asset/get-all-asset',
    timeout: 5000,
    signal,
  });
  const logos = new Map<string, string>();
  for (const { assetCode, logoUrl } of catalog.data) {
    if (
      assetCode &&
      logoUrl &&
      /^https:\/\/(?:bin|ex)\.bnbstatic\.com\//i.test(logoUrl)
    ) {
      logos.set(assetCode, logoUrl);
    }
  }
  if (!logos.size) throw new Error('Empty token logo catalog');
  return logos;
}

// Hyperliquid uses a lowercase k for contracts on 1,000 units of a token.
// Keep ordinary uppercase tickers such as KAS intact.
export function logoSymbol(base: string) {
  return base.replace(/^k(?=[A-Z0-9])/, '');
}

export function backupLogo(symbol: string) {
  if (!/^[A-Z0-9]+$/.test(symbol)) return undefined;
  return (
    'https://assets.coincap.io/assets/icons/' + symbol.toLowerCase() + '@2x.png'
  );
}
