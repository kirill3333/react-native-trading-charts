import { afterEach, expect, it, jest } from '@jest/globals';
import { QueryClient, QueryClientProvider } from '@tanstack/react-query';
import { Image, Text } from 'react-native';
import { act, create, type ReactTestRenderer } from 'react-test-renderer';
import { AxiosHeaders } from 'axios';

import { binanceHttp } from '../api/http';
import { fetchTokenLogos, logoSymbol } from '../api/tokenLogos';
import { TokenLogo, TokenLogoProvider } from '../components/markets/TokenLogo';
import { AppThemeProvider } from '../themeContext';

function catalog() {
  return jest.spyOn(binanceHttp, 'request').mockResolvedValue({
    status: 200,
    statusText: 'OK',
    headers: {},
    config: { headers: new AxiosHeaders() },
    data: {
      data: [
        {
          assetCode: 'BTC',
          logoUrl: 'https://bin.bnbstatic.com/image/one.png',
        },
        {
          assetCode: 'PEPE',
          logoUrl: 'https://bin.bnbstatic.com/image/two.png',
        },
        { assetCode: 'X', logoUrl: null },
        {
          assetCode: 'Y',
          logoUrl: 'https://bin.bnbstatic.com.example.org/unknown.png',
        },
      ],
    },
  });
}

afterEach(() => {
  jest.restoreAllMocks();
});

it('indexes the returned image URLs and preserves ticker case when handling contract multipliers', async () => {
  catalog();
  const logos = await fetchTokenLogos();
  expect(logos.size).toBe(2);
  expect(logos.get(logoSymbol('kPEPE'))).toBe(
    'https://bin.bnbstatic.com/image/two.png'
  );
  expect(logoSymbol('KAS')).toBe('KAS');
  expect(logoSymbol('1000SATS')).toBe('1000SATS');
});

it('shares the catalog and resets a failed image when its row is recycled', async () => {
  const request = catalog();
  const client = new QueryClient({
    defaultOptions: { queries: { gcTime: Infinity } },
  });
  const view = (symbol: string) => (
    <QueryClientProvider client={client}>
      <TokenLogoProvider>
        <AppThemeProvider mode="dark">
          <TokenLogo symbol={symbol} />
          <TokenLogo symbol="BTC" />
        </AppThemeProvider>
      </TokenLogoProvider>
    </QueryClientProvider>
  );
  let renderer!: ReactTestRenderer;
  await act(async () => {
    renderer = create(view('kPEPE'));
    await Promise.resolve();
  });
  await act(async () => {
    await new Promise<void>((resolve) => setTimeout(resolve, 0));
  });
  const first = () => {
    // SAFETY: TokenLogo renders the native Image with a URI source and an error callback.
    return renderer.root.findAllByType(Image)[0]!.props as {
      source: { uri: string };
      onError: () => void;
    };
  };
  expect(first().source.uri).toBe('https://bin.bnbstatic.com/image/two.png');
  act(() => first().onError());
  expect(first().source.uri).toContain('pepe@2x.png');
  act(() => first().onError());
  expect(renderer.root.findByType(Text).props.children).toBe('PE');
  act(() => renderer.update(view('BTC')));
  expect(first().source.uri).toBe('https://bin.bnbstatic.com/image/one.png');
  expect(renderer.root.findAllByType(Image)).toHaveLength(2);
  expect(request).toHaveBeenCalledTimes(1);
  act(() => renderer.unmount());
  client.clear();
});
