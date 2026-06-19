import type { BinPrediction, FillLevelHistory, WasteType } from './types';

/**
 * Bin Fill Level Prediction System
 * 
 * Uses linear regression on historical fill level data to predict
 * when bins will reach full capacity (100%).
 */

// Calculate fill rate using linear regression
export function calculateFillRate(history: FillLevelHistory[], binType: WasteType): number {
  if (history.length < 2) return 0;

  const dataPoints = history.map((h, index) => ({
    x: index,
    y: h[binType],
  }));

  // Calculate linear regression slope (fill rate per time unit)
  const n = dataPoints.length;
  const sumX = dataPoints.reduce((sum, p) => sum + p.x, 0);
  const sumY = dataPoints.reduce((sum, p) => sum + p.y, 0);
  const sumXY = dataPoints.reduce((sum, p) => sum + p.x * p.y, 0);
  const sumX2 = dataPoints.reduce((sum, p) => sum + p.x * p.x, 0);

  const slope = (n * sumXY - sumX * sumY) / (n * sumX2 - sumX * sumX);
  
  return slope;
}

// Determine trend from fill rate
export function determineTrend(fillRate: number): 'increasing' | 'stable' | 'decreasing' {
  if (fillRate > 0.5) return 'increasing';
  if (fillRate < -0.5) return 'decreasing';
  return 'stable';
}

// Calculate prediction confidence based on data consistency
export function calculateConfidence(
  history: FillLevelHistory[],
  binType: WasteType
): 'high' | 'medium' | 'low' {
  if (history.length < 3) return 'low';
  if (history.length < 6) return 'medium';

  // Calculate variance in fill rate changes
  const changes: number[] = [];
  for (let i = 1; i < history.length; i++) {
    changes.push(history[i][binType] - history[i - 1][binType]);
  }

  const avgChange = changes.reduce((a, b) => a + b, 0) / changes.length;
  const variance = changes.reduce((sum, c) => sum + Math.pow(c - avgChange, 2), 0) / changes.length;

  if (variance < 5) return 'high';
  if (variance < 15) return 'medium';
  return 'low';
}

// Main prediction function
export function predictBinFillLevel(
  currentFillLevel: number,
  history: FillLevelHistory[],
  binType: WasteType,
  hoursPerDataPoint: number = 1
): BinPrediction {
  const fillRate = calculateFillRate(history, binType);
  const trend = determineTrend(fillRate);
  const confidence = calculateConfidence(history, binType);

  // Calculate hours until full (100%)
  let hoursUntilFull: number | null = null;
  let estimatedFullTime: Date | null = null;

  if (fillRate > 0 && currentFillLevel < 100) {
    const remainingCapacity = 100 - currentFillLevel;
    hoursUntilFull = Math.ceil((remainingCapacity / fillRate) * hoursPerDataPoint);
    
    // Cap at reasonable maximum (30 days)
    if (hoursUntilFull > 720) {
      hoursUntilFull = null;
    } else {
      estimatedFullTime = new Date();
      estimatedFullTime.setHours(estimatedFullTime.getHours() + hoursUntilFull);
    }
  }

  return {
    estimatedFullTime,
    hoursUntilFull,
    fillRate: Math.round(fillRate * 100) / 100, // percentage per hour
    confidence,
    trend,
  };
}

// Format prediction time for display
export function formatPredictionTime(prediction: BinPrediction): string {
  if (!prediction.hoursUntilFull || !prediction.estimatedFullTime) {
    return 'N/A';
  }

  const hours = prediction.hoursUntilFull;
  
  if (hours < 1) {
    return 'Less than 1 hour';
  }
  if (hours < 24) {
    return `~${hours} hour${hours === 1 ? '' : 's'}`;
  }
  
  const days = Math.floor(hours / 24);
  const remainingHours = hours % 24;
  
  if (days === 1) {
    return remainingHours > 0 ? `~1 day ${remainingHours}h` : '~1 day';
  }
  
  return `~${days} days`;
}

// Get urgency level based on prediction
export function getPredictionUrgency(
  prediction: BinPrediction
): 'critical' | 'warning' | 'normal' {
  if (!prediction.hoursUntilFull) return 'normal';
  
  if (prediction.hoursUntilFull <= 6) return 'critical';
  if (prediction.hoursUntilFull <= 24) return 'warning';
  return 'normal';
}

// Generate future predictions for charting
export function generateFuturePredictions(
  currentFillLevel: number,
  fillRate: number,
  hoursAhead: number = 48
): { hour: number; predicted: number }[] {
  const predictions: { hour: number; predicted: number }[] = [];
  
  for (let hour = 0; hour <= hoursAhead; hour += 2) {
    const predicted = Math.min(100, Math.max(0, currentFillLevel + (fillRate * hour)));
    predictions.push({ hour, predicted: Math.round(predicted) });
  }
  
  return predictions;
}

// Calculate recommended pickup time
export function getRecommendedPickupTime(prediction: BinPrediction): Date | null {
  if (!prediction.estimatedFullTime || !prediction.hoursUntilFull) {
    return null;
  }
  
  // Recommend pickup when bin reaches 80%
  const hoursTo80Percent = Math.floor(prediction.hoursUntilFull * 0.8);
  const pickupTime = new Date();
  pickupTime.setHours(pickupTime.getHours() + hoursTo80Percent);
  
  return pickupTime;
}
