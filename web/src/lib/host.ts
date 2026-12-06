type HostCommand = "window:drag" | "open:discord" | "app:ready" | `export:${string}`;

interface WebViewBridge {
  postMessage(message: string): void;
  addEventListener(type: "message", listener: (event: MessageEvent) => void): void;
  removeEventListener(type: "message", listener: (event: MessageEvent) => void): void;
}

declare global {
  interface Window {
    chrome?: { webview?: WebViewBridge };
  }
}

export const bridge = window.chrome?.webview;

export function send(command: HostCommand) {
  bridge?.postMessage(command);
}
