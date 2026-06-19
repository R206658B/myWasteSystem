import useSWR from 'swr';
import type { BinData, DeviceStatus, WasteStatistics, Alert, HistoricalDataPoint } from '@/lib/types';

interface DashboardData {
  bins: BinData[];
  device: DeviceStatus;
  stats: WasteStatistics;
  alerts: Alert[];
  charts: {
    weekly: HistoricalDataPoint[];
    hourly: HistoricalDataPoint[];
  };
}

interface ApiResponse {
  success: boolean;
  timestamp: number;
  data: DashboardData;
}

const fetcher = async (url: string): Promise<DashboardData> => {
  const res = await fetch(url);
  if (!res.ok) {
    throw new Error('Failed to fetch data');
  }
  const json: ApiResponse = await res.json();
  
  // Convert date strings back to Date objects
  return {
    ...json.data,
    bins: json.data.bins.map(bin => ({
      ...bin,
      lastUpdated: new Date(bin.lastUpdated),
    })),
    device: {
      ...json.data.device,
      lastSeen: new Date(json.data.device.lastSeen),
    },
    alerts: json.data.alerts.map(alert => ({
      ...alert,
      timestamp: new Date(alert.timestamp),
    })),
    charts: {
      weekly: json.data.charts.weekly.map(point => ({
        ...point,
        timestamp: new Date(point.timestamp),
      })),
      hourly: json.data.charts.hourly.map(point => ({
        ...point,
        timestamp: new Date(point.timestamp),
      })),
    },
  };
};

export function useWasteData() {
  // Get refresh settings from localStorage
  const getRefreshInterval = () => {
    if (typeof window === 'undefined') return 30000; // SSR fallback
    
    const autoRefresh = localStorage.getItem('dashboard_autoRefresh') !== 'false'; // Default true
    if (!autoRefresh) return 0; // No auto-refresh
    
    const interval = localStorage.getItem('dashboard_refreshInterval');
    return interval ? parseInt(interval) * 1000 : 30000; // Default 30 seconds
  };

  const { data, error, isLoading, mutate } = useSWR<DashboardData>(
    '/api/stats',
    fetcher,
    {
      refreshInterval: getRefreshInterval(),
      revalidateOnFocus: true,
      dedupingInterval: 5000,
    }
  );

  return {
    data,
    isLoading,
    isError: !!error,
    error,
    refresh: mutate,
  };
}
