import { NextResponse } from 'next/server';
import { 
  getMockBinData, 
  getMockDeviceStatus, 
  getMockStatistics, 
  getMockAlerts,
  generateHistoricalData,
  generateHourlyData
} from '@/lib/mock-data';

// GET - Return dashboard statistics
export async function GET() {
  try {
    // In production, this would fetch from a database
    // For demo, we use mock data with some randomization
    
    const bins = getMockBinData().map(bin => ({
      ...bin,
      fillLevel: Math.min(100, Math.max(10, bin.fillLevel + Math.floor(Math.random() * 10 - 5))),
      wasteCount: bin.wasteCount + Math.floor(Math.random() * 5),
      lastUpdated: new Date(),
    }));

    const device = {
      ...getMockDeviceStatus(),
      lastSeen: new Date(),
      wifiRSSI: -40 - Math.floor(Math.random() * 20),
      uptime: getMockDeviceStatus().uptime + Math.floor(Date.now() / 1000) % 3600,
    };

    const stats = {
      ...getMockStatistics(),
      todayTotal: getMockStatistics().todayTotal + Math.floor(Math.random() * 10),
    };

    const alerts = getMockAlerts();
    const weeklyData = generateHistoricalData(7);
    const hourlyData = generateHourlyData();

    return NextResponse.json({
      success: true,
      timestamp: Date.now(),
      data: {
        bins,
        device,
        stats,
        alerts,
        charts: {
          weekly: weeklyData,
          hourly: hourlyData,
        },
      },
    });
  } catch (error) {
    console.error('[API] Error fetching stats:', error);
    return NextResponse.json(
      { error: 'Internal server error' },
      { status: 500 }
    );
  }
}
