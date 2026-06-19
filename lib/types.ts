// Waste Management System Types

export type WasteType = 'dry' | 'wet' | 'metal';

export type SystemState = 
  | 'idle' 
  | 'detecting' 
  | 'classifying' 
  | 'segregating' 
  | 'disposing' 
  | 'error' 
  | 'maintenance';

export type BinStatus = 'empty' | 'low' | 'medium' | 'high' | 'full';

export interface BinData {
  type: WasteType;
  fillLevel: number;
  status: BinStatus;
  wasteCount: number;
  lastUpdated: Date;
  prediction?: BinPrediction;
}

export interface BinPrediction {
  estimatedFullTime: Date | null;
  hoursUntilFull: number | null;
  fillRate: number; // percentage per hour
  confidence: 'high' | 'medium' | 'low';
  trend: 'increasing' | 'stable' | 'decreasing';
}

export interface SensorReading {
  ultrasonicDistance: number;
  moistureLevel: number;
  metalDetected: boolean;
  timestamp: Date;
}

export interface DeviceStatus {
  deviceId: string;
  location: string;
  state: SystemState;
  lidOpen: boolean;
  wifiRSSI: number;
  uptime: number;
  lastSeen: Date;
  isOnline: boolean;
}

export interface WasteStatistics {
  totalWaste: number;
  dryWaste: number;
  wetWaste: number;
  metalWaste: number;
  todayTotal: number;
  weeklyTotal: number;
  monthlyTotal: number;
}

export interface HistoricalDataPoint {
  timestamp: Date;
  dry: number;
  wet: number;
  metal: number;
}

export interface Alert {
  id: string;
  type: 'warning' | 'error' | 'info';
  message: string;
  deviceId: string;
  timestamp: Date;
  resolved: boolean;
}

export interface FillLevelHistory {
  timestamp: Date;
  dry: number;
  wet: number;
  metal: number;
}

export interface WasteDataPayload {
  deviceId: string;
  location: string;
  timestamp: number;
  fillLevels: {
    dry: number;
    wet: number;
    metal: number;
  };
  wasteCounts: {
    dry: number;
    wet: number;
    metal: number;
    total: number;
  };
  status: {
    state: number;
    lidOpen: boolean;
    wifiRSSI: number;
    uptime: number;
    errorCode: number;
  };
}
