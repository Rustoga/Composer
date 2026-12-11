import type { AppProps } from 'next/app';
import '@/styles/raja/raja.css';

export default function App({ Component, pageProps }: AppProps) {
  return <Component {...pageProps} />;
}