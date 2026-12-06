import type { MessageKey } from "./locales";

export const systemRows: MessageKey[] = [
  "os",
  "build",
  "architecture",
  "cpu",
  "cores",
  "gpu",
  "gpuDriver",
  "gpuScheduling",
  "memory",
  "display",
  "systemDisk",
  "motherboard",
  "bios",
  "biosDate",
  "firmware",
  "installDate",
  "uptime",
];

export const securityRows: MessageKey[] = [
  "secureBoot",
  "tpm",
  "virtualization",
  "hypervisor",
  "vbs",
  "hvci",
  "credentialGuard",
  "kernelDma",
  "lsaProtection",
  "testSigning",
  "kernelDebug",
  "driverBlocklist",
  "smartAppControl",
  "uac",
  "firewall",
  "remoteDesktop",
  "bitlocker",
];

export const detectionSections = ["antiCheats", "debuggers"] satisfies MessageKey[];

export const serialSections = [
  "serialBoard",
  "serialCpu",
  "serialStorage",
  "serialNetwork",
  "serialDisplay",
  "serialWindows",
] satisfies MessageKey[];

export type SerialSectionId = (typeof serialSections)[number];
