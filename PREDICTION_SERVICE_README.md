# Smart Waste Management - Python Prediction Service

This Python service provides machine learning algorithms for predicting waste bin fill levels in the Smart Waste Management System.

## Features

- **Multiple ML Algorithms**: Random Forest, Linear Regression, Time Series Analysis
- **Real-time Predictions**: RESTful API for instant fill level predictions
- **Continuous Learning**: Models automatically train on new sensor data
- **Multi-bin Support**: Separate models for dry, wet, and metal waste bins
- **Confidence Scoring**: Each prediction includes confidence level
- **Fallback Mechanisms**: Graceful degradation when models aren't trained

## Installation

1. **Create Virtual Environment** (recommended):
   ```bash
   python3 -m venv .venv
   source .venv/bin/activate
   ```

2. **Install Python Dependencies**:
   ```bash
   pip install -r requirements.txt
   ```

3. **Run the Service**:
   ```bash
   python prediction_service.py
   ```

   Or use the startup script (automatically handles virtual environment):
   ```bash
   ./start_prediction_service.sh
   ```

The service will start on `http://localhost:5000`

## Testing

Run the test script to verify the prediction algorithms work correctly:

```bash
python test_prediction.py
```

This will test the ML models with sample data and show prediction accuracy.

## API Endpoints

### POST /predict
Get fill level predictions for waste bins.

**Request Body**:
```json
{
  "deviceId": "esp8266_001",
  "timestamp": 1640995200,
  "dryHistory": [25.5, 28.3, 32.1, 29.8, 35.2, 38.7, 42.1, 39.5, 45.8, 48.2],
  "wetHistory": [15.2, 18.9, 22.4, 19.7, 25.1, 28.6, 31.9, 29.3, 34.8, 37.2],
  "metalHistory": [5.1, 7.8, 9.2, 8.5, 12.3, 14.7, 16.8, 15.2, 18.9, 21.1],
  "currentWasteCount": {
    "dry": 45,
    "wet": 32,
    "metal": 12,
    "total": 89
  }
}
```

**Response**:
```json
{
  "deviceId": "esp8266_001",
  "timestamp": 1640995200,
  "predictions": {
    "dry": {
      "prediction": 52.3,
      "method": "random_forest",
      "confidence": 0.85,
      "features_used": 14
    },
    "wet": {
      "prediction": 41.7,
      "method": "random_forest",
      "confidence": 0.82,
      "features_used": 14
    },
    "metal": {
      "prediction": 24.1,
      "method": "random_forest",
      "confidence": 0.78,
      "features_used": 14
    }
  },
  "server_time": "2023-12-01T10:30:00"
}
```

### GET /health
Check service health and model training status.

**Response**:
```json
{
  "status": "healthy",
  "models": {
    "dry": true,
    "wet": true,
    "metal": false
  },
  "timestamp": "2023-12-01T10:30:00"
}
```

### POST /train
Manually train models with historical data.

**Request Body**:
```json
{
  "dryHistory": [25.5, 28.3, 32.1, 29.8, 35.2],
  "wetHistory": [15.2, 18.9, 22.4, 19.7, 25.1],
  "metalHistory": [5.1, 7.8, 9.2, 8.5, 12.3],
  "wasteCounts": {
    "dry": 45,
    "wet": 32,
    "metal": 12
  },
  "dryActual": [30.2, 33.1, 36.8, 34.2, 39.7],
  "wetActual": [18.9, 22.4, 26.1, 23.8, 28.3],
  "metalActual": [7.8, 10.2, 12.8, 11.5, 15.3]
}
```

## Machine Learning Features

The service uses the following features for predictions:

- **Statistical Features**: Mean, standard deviation, min, max, median of historical data
- **Trend Analysis**: Linear regression slope to detect increasing/decreasing trends
- **Waste Count Features**: Current waste counts for each bin type
- **Time-based Features**: Hour of day, business hours indicator, day of week
- **Threshold Analysis**: Count of high (>80%) and low (<30%) readings

## Model Training

Models are automatically trained when:
- Sufficient historical data is available (minimum 10 readings)
- New predictions are requested
- Manual training is triggered via the `/train` endpoint

Trained models are saved to disk in the `models/` directory for persistence.

## Integration with ESP8266

The ESP8266 firmware sends sensor data every minute to this service:

```cpp
// Example ESP8266 integration
HTTPClient http;
http.begin("http://192.168.84.223:3000/predict");
http.addHeader("Content-Type", "application/json");

// Send historical data
String payload = "{";
payload += "\"deviceId\":\"esp8266_001\",";
payload += "\"dryHistory\":[" + getHistoryString(dryHistory) + "],";
// ... other data
payload += "}";

int httpResponseCode = http.POST(payload);
```

## Configuration

- **Port**: 5000 (configurable)
- **Model Directory**: `models/` (auto-created)
- **History Size**: Minimum 5 readings for training
- **Prediction Range**: 0-100% (automatically clamped)

## Dependencies

- Flask: Web framework
- scikit-learn: Machine learning algorithms
- NumPy: Numerical computations
- Pandas: Data manipulation
- joblib: Model serialization

## Monitoring

The service provides health checks and training metrics. Monitor the `/health` endpoint to ensure models are properly trained and the service is responding.

## Future Enhancements

- LSTM neural networks for time series prediction
- ARIMA models for seasonal waste patterns
- Anomaly detection for sensor failures
- Multi-device model aggregation
- Real-time model updates via WebSocket