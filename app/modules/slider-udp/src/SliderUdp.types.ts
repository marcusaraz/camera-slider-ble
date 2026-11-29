export type UdpMessage = {
  data: string; // base64
  host: string;
  port: number;
};

export type SliderUdpModuleEvents = {
  onMessage: (message: UdpMessage) => void;
};
