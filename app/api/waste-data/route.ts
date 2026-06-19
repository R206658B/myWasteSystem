import { NextRequest, NextResponse } from 'next/server';
import type { WasteDataPayload } from '@/lib/types';

// In-memory storage for demonstration (use a database in production)
const wasteDataStore: Map<string, WasteDataPayload[]> = new Map();

// POST - Receive data from ESP8266
export async function POST(request: NextRequest) {
  try {
    const apiKey = request.headers.get('X-API-Key');
    
    // Basic API key validation (implement proper auth in production)
    if (!apiKey || apiKey.length < 8) {
      return NextResponse.json(
        { error: 'Invalid or missing API key' },
        { status: 401 }
      );
    }

    const data: WasteDataPayload = await request.json();

    // Validate required fields
    if (!data.deviceId || !data.fillLevels || !data.wasteCounts) {
      return NextResponse.json(
        { error: 'Missing required fields' },
        { status: 400 }
      );
    }

    // Store the data
    const deviceData = wasteDataStore.get(data.deviceId) || [];
    deviceData.push({
      ...data,
      timestamp: Date.now(),
    });

    // Keep only last 1000 entries per device
    if (deviceData.length > 1000) {
      deviceData.shift();
    }

    wasteDataStore.set(data.deviceId, deviceData);

    console.log(`[API] Received data from ${data.deviceId}:`, {
      fillLevels: data.fillLevels,
      wasteCounts: data.wasteCounts,
      state: data.status?.state,
    });

    // Check for alerts
    const alerts = [];
    if (data.fillLevels.dry >= 85) {
      alerts.push({ type: 'warning', message: 'Dry bin fill level high' });
    }
    if (data.fillLevels.wet >= 85) {
      alerts.push({ type: 'warning', message: 'Wet bin fill level high' });
    }
    if (data.fillLevels.metal >= 85) {
      alerts.push({ type: 'warning', message: 'Metal bin fill level high' });
    }

    return NextResponse.json({
      success: true,
      message: 'Data received successfully',
      timestamp: Date.now(),
      alerts: alerts.length > 0 ? alerts : undefined,
    });
  } catch (error) {
    console.error('[API] Error processing waste data:', error);
    return NextResponse.json(
      { error: 'Internal server error' },
      { status: 500 }
    );
  }
}

// GET - Retrieve data for dashboard
export async function GET(request: NextRequest) {
  try {
    const { searchParams } = new URL(request.url);
    const deviceId = searchParams.get('deviceId');
    const limit = parseInt(searchParams.get('limit') || '100', 10);

    if (deviceId) {
      // Return data for specific device
      const deviceData = wasteDataStore.get(deviceId) || [];
      return NextResponse.json({
        success: true,
        deviceId,
        data: deviceData.slice(-limit),
        count: deviceData.length,
      });
    }

    // Return all devices summary
    const summary = Array.from(wasteDataStore.entries()).map(([id, data]) => {
      const latest = data[data.length - 1];
      return {
        deviceId: id,
        latestData: latest,
        totalEntries: data.length,
        lastSeen: latest?.timestamp || null,
      };
    });

    return NextResponse.json({
      success: true,
      devices: summary,
      totalDevices: summary.length,
    });
  } catch (error) {
    console.error('[API] Error fetching waste data:', error);
    return NextResponse.json(
      { error: 'Internal server error' },
      { status: 500 }
    );
  }
}
