import type { BinData, DeviceStatus, WasteStatistics, HistoricalDataPoint, Alert, FillLevelHistory, WasteType } from './types';
import { predictBinFillLevel } from './prediction';

// Generate mock historical data for charts
export function generateHistoricalData(days: number = 7): HistoricalDataPoint[] {
  const data: HistoricalDataPoint[] = [];
  const now = new Date();
  
  for (let i = days - 1; i >= 0; i--) {
    const date = new Date(now);
    date.setDate(date.getDate() - i);
    
    data.push({
      timestamp: date,
      dry: Math.floor(Math.random() * 50) + 20,
      wet: Math.floor(Math.random() * 40) + 15,
      metal: Math.floor(Math.random() * 20) + 5,
    });
  }
  
  return data;
}

// Generate hourly data for today
export function generateHourlyData(): HistoricalDataPoint[] {
  const data: HistoricalDataPoint[] = [];
  const now = new Date();
  const currentHour = now.getHours();
  
  for (let i = 0; i <= currentHour; i++) {
    const date = new Date(now);
    date.setHours(i, 0, 0, 0);
    
    data.push({
      timestamp: date,
      dry: Math.floor(Math.random() * 10) + 2,
      wet: Math.floor(Math.random() * 8) + 1,
      metal: Math.floor(Math.random() * 5),
    });
  }
  
  return data;
}

// Generate fill level history for predictions (hourly data)
export function generateFillLevelHistory(hours: number = 24): FillLevelHistory[] {
  const history: FillLevelHistory[] = [];
  const now = new Date();
  
  // Starting fill levels
  let dryLevel = 20;
  let wetLevel = 35;
  let metalLevel = 10;
  
  for (let i = hours; i >= 0; i--) {
    const timestamp = new Date(now);
    timestamp.setHours(timestamp.getHours() - i);
    
    // Simulate realistic fill rate patterns (higher during day hours)
    const hour = timestamp.getHours();
    const isBusinessHours = hour >= 8 && hour <= 18;
    const multiplier = isBusinessHours ? 1.5 : 0.5;
    
    // Add some randomness to simulate real-world variations
    dryLevel = Math.min(100, dryLevel + (Math.random() * 2 + 0.5) * multiplier);
    wetLevel = Math.min(100, wetLevel + (Math.random() * 2.5 + 1) * multiplier);
    metalLevel = Math.min(100, metalLevel + (Math.random() * 1 + 0.2) * multiplier);
    
    history.push({
      timestamp,
      dry: Math.round(dryLevel),
      wet: Math.round(wetLevel),
      metal: Math.round(metalLevel),
    });
  }
  
  return history;
}

// Get current fill levels from history
export function getCurrentFillLevels(history: FillLevelHistory[]): { dry: number; wet: number; metal: number } {
  if (history.length === 0) {
    return { dry: 45, wet: 72, metal: 28 };
  }
  const latest = history[history.length - 1];
  return {
    dry: latest.dry,
    wet: latest.wet,
    metal: latest.metal,
  };
}

// Mock bin data
export function getMockBinData(history?: FillLevelHistory[]): BinData[] {
  const fillHistory = history || generateFillLevelHistory(24);
  const currentLevels = getCurrentFillLevels(fillHistory);
  const binTypes: WasteType[] = ['dry', 'wet', 'metal'];
  
  return binTypes.map((type) => {
    const fillLevel = currentLevels[type];
    const prediction = predictBinFillLevel(fillLevel, fillHistory, type, 1);
    
    return {
      type,
      fillLevel,
      status: getFillLevelStatus(fillLevel),
      wasteCount: type === 'dry' ? 234 : type === 'wet' ? 156 : 89,
      lastUpdated: new Date(),
      prediction,
    };
  });
}

// Mock device status
export function getMockDeviceStatus(): DeviceStatus {
  return {
    deviceId: 'WASTE_BIN_001',
    location: 'Building A - Floor 1',
    state: 'idle',
    lidOpen: false,
    wifiRSSI: -45,
    uptime: 86400,
    lastSeen: new Date(),
    isOnline: true,
  };
}

// Mock statistics
export function getMockStatistics(): WasteStatistics {
  return {
    totalWaste: 15234,
    dryWaste: 8456,
    wetWaste: 4523,
    metalWaste: 2255,
    todayTotal: 127,
    weeklyTotal: 892,
    monthlyTotal: 3456,
  };
}

// Mock alerts
export function getMockAlerts(): Alert[] {
  return [
    {
      id: '1',
      type: 'warning',
      message: 'Wet bin fill level at 72% - Schedule pickup soon',
      deviceId: 'WASTE_BIN_001',
      timestamp: new Date(Date.now() - 1800000),
      resolved: false,
    },
    {
      id: '2',
      type: 'info',
      message: 'Daily maintenance check completed',
      deviceId: 'WASTE_BIN_001',
      timestamp: new Date(Date.now() - 7200000),
      resolved: true,
    },
    {
      id: '3',
      type: 'error',
      message: 'WiFi signal weak (-75 dBm) - Connection may be unstable',
      deviceId: 'WASTE_BIN_002',
      timestamp: new Date(Date.now() - 3600000),
      resolved: false,
    },
  ];
}

// Get fill level status from percentage
export function getFillLevelStatus(level: number): string {
  if (level >= 95) return 'full';
  if (level >= 85) return 'high';
  if (level >= 60) return 'medium';
  if (level >= 30) return 'low';
  return 'empty';
}

// Format uptime to readable string
export function formatUptime(seconds: number): string {
  const days = Math.floor(seconds / 86400);
  const hours = Math.floor((seconds % 86400) / 3600);
  const minutes = Math.floor((seconds % 3600) / 60);
  
  if (days > 0) {
    return `${days}d ${hours}h ${minutes}m`;
  }
  if (hours > 0) {
    return `${hours}h ${minutes}m`;
  }
  return `${minutes}m`;
}

// Get WiFi signal strength description
export function getWifiStrength(rssi: number): { label: string; color: string } {
  if (rssi >= -50) return { label: 'Excellent', color: 'text-chart-1' };
  if (rssi >= -60) return { label: 'Good', color: 'text-chart-1' };
  if (rssi >= -70) return { label: 'Fair', color: 'text-chart-3' };
  return { label: 'Weak', color: 'text-chart-4' };
}
