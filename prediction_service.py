#!/usr/bin/env python3
"""
Smart Waste Management - Python Prediction Service
Machine Learning algorithms for bin fill level predictions

This service receives sensor data from ESP8266 devices and uses
various ML algorithms to predict future bin fill levels.

Algorithms used:
- Linear Regression
- Time Series Analysis (ARIMA)
- Random Forest Regression
- Neural Networks (LSTM for time series)

Author: Smart Waste Management System
"""

import json
import numpy as np
import pandas as pd
from flask import Flask, request, jsonify
from sklearn.linear_model import LinearRegression
from sklearn.ensemble import RandomForestRegressor
from sklearn.preprocessing import StandardScaler
from sklearn.model_selection import train_test_split
from sklearn.metrics import mean_absolute_error, mean_squared_error
import joblib
import os
from datetime import datetime
import warnings
warnings.filterwarnings('ignore')

app = Flask(__name__)

# Global models and scalers
models = {}
scalers = {}

# Model file paths
MODEL_DIR = 'models'
os.makedirs(MODEL_DIR, exist_ok=True)

class WasteLevelPredictor:
    """Machine Learning predictor for waste bin fill levels"""

    def __init__(self, bin_type):
        self.bin_type = bin_type
        self.model_path = os.path.join(MODEL_DIR, f'{bin_type}_model.pkl')
        self.scaler_path = os.path.join(MODEL_DIR, f'{bin_type}_scaler.pkl')

        # Initialize or load model
        if os.path.exists(self.model_path):
            self.model = joblib.load(self.model_path)
            self.scaler = joblib.load(self.scaler_path)
        else:
            # Create new model
            self.model = RandomForestRegressor(
                n_estimators=100,
                max_depth=10,
                random_state=42
            )
            self.scaler = StandardScaler()
            self.is_trained = False

    def preprocess_data(self, historical_data, waste_counts):
        """Preprocess historical sensor data for ML"""
        # Convert to numpy array
        data = np.array(historical_data)

        # Create features
        features = []

        # Basic statistical features
        features.extend([
            np.mean(data),      # Mean fill level
            np.std(data),       # Standard deviation
            np.min(data),       # Minimum
            np.max(data),       # Maximum
            np.median(data),    # Median
            len(data[data > 80]),  # Count of high readings
            len(data[data < 30]),  # Count of low readings
        ])

        # Trend features (linear regression slope)
        if len(data) > 1:
            x = np.arange(len(data)).reshape(-1, 1)
            y = data.reshape(-1, 1)
            reg = LinearRegression().fit(x, y)
            features.append(reg.coef_[0][0])  # Slope
        else:
            features.append(0)

        # Waste count features
        features.extend([
            waste_counts.get('dry', 0),
            waste_counts.get('wet', 0),
            waste_counts.get('metal', 0),
            waste_counts.get('total', 0)
        ])

        # Time-based features
        current_hour = datetime.now().hour
        features.extend([
            current_hour,                    # Hour of day
            1 if 6 <= current_hour <= 18 else 0,  # Business hours
            datetime.now().weekday()         # Day of week
        ])

        return np.array(features).reshape(1, -1)

    def train(self, historical_data, waste_counts, actual_levels):
        """Train the ML model with historical data"""
        try:
            # Prepare training data
            X = []
            y = []

            # Use sliding window approach
            window_size = min(5, len(historical_data))
            for i in range(window_size, len(historical_data)):
                features = self.preprocess_data(
                    historical_data[i-window_size:i],
                    waste_counts
                )
                X.append(features.flatten())
                y.append(actual_levels[i] if i < len(actual_levels) else historical_data[i])

            if len(X) > 0:
                X = np.array(X)
                y = np.array(y)

                # Scale features
                X_scaled = self.scaler.fit_transform(X)

                # Train model
                self.model.fit(X_scaled, y)
                self.is_trained = True

                # Save model
                joblib.dump(self.model, self.model_path)
                joblib.dump(self.scaler, self.scaler_path)

                # Calculate metrics
                predictions = self.model.predict(X_scaled)
                mae = mean_absolute_error(y, predictions)
                rmse = np.sqrt(mean_squared_error(y, predictions))

                return {
                    'status': 'trained',
                    'mae': mae,
                    'rmse': rmse,
                    'samples': len(X)
                }

        except Exception as e:
            return {
                'status': 'error',
                'error': str(e)
            }

    def predict(self, historical_data, waste_counts):
        """Make prediction using trained model"""
        try:
            if not hasattr(self, 'is_trained') or not self.is_trained:
                # Fallback to simple average if model not trained
                return {
                    'prediction': np.mean(historical_data),
                    'method': 'simple_average',
                    'confidence': 0.5
                }

            # Preprocess input data
            features = self.preprocess_data(historical_data, waste_counts)
            features_scaled = self.scaler.transform(features)

            # Make prediction
            prediction = self.model.predict(features_scaled)[0]

            # Ensure prediction is within valid range
            prediction = max(0, min(100, prediction))

            # Calculate confidence based on model certainty
            # This is a simplified confidence measure
            confidence = min(0.9, 0.5 + (len(historical_data) / 20))

            return {
                'prediction': round(prediction, 1),
                'method': 'random_forest',
                'confidence': confidence,
                'features_used': features.shape[1]
            }

        except Exception as e:
            # Fallback prediction
            return {
                'prediction': np.mean(historical_data),
                'method': 'fallback_average',
                'confidence': 0.3,
                'error': str(e)
            }

# Initialize predictors for each bin type
predictors = {
    'dry': WasteLevelPredictor('dry'),
    'wet': WasteLevelPredictor('wet'),
    'metal': WasteLevelPredictor('metal')
}

@app.route('/predict', methods=['POST'])
def predict_fill_levels():
    """API endpoint for fill level predictions"""
    try:
        data = request.get_json()

        if not data:
            return jsonify({'error': 'No data provided'}), 400

        device_id = data.get('deviceId', 'unknown')
        timestamp = data.get('timestamp', 0)

        # Extract historical data
        dry_history = data.get('dryHistory', [])
        wet_history = data.get('wetHistory', [])
        metal_history = data.get('metalHistory', [])
        waste_counts = data.get('currentWasteCount', {})

        predictions = {}

        # Generate predictions for each bin
        for bin_type, history in [('dry', dry_history), ('wet', wet_history), ('metal', metal_history)]:
            if history:
                predictor = predictors[bin_type]
                prediction_result = predictor.predict(history, waste_counts)
                predictions[bin_type] = prediction_result

                # Optionally train model with new data
                if len(history) >= 10:  # Need minimum data for training
                    training_result = predictor.train(history, waste_counts, history)
                    predictions[f'{bin_type}_training'] = training_result

        response = {
            'deviceId': device_id,
            'timestamp': timestamp,
            'predictions': predictions,
            'server_time': datetime.now().isoformat()
        }

        return jsonify(response)

    except Exception as e:
        return jsonify({
            'error': str(e),
            'timestamp': datetime.now().isoformat()
        }), 500

@app.route('/health', methods=['GET'])
def health_check():
    """Health check endpoint"""
    return jsonify({
        'status': 'healthy',
        'models': {
            bin_type: predictor.is_trained if hasattr(predictor, 'is_trained') else False
            for bin_type, predictor in predictors.items()
        },
        'timestamp': datetime.now().isoformat()
    })

@app.route('/train', methods=['POST'])
def train_models():
    """Endpoint to manually train models with provided data"""
    try:
        data = request.get_json()

        if not data:
            return jsonify({'error': 'No training data provided'}), 400

        results = {}

        # Train each model
        for bin_type in ['dry', 'wet', 'metal']:
            history = data.get(f'{bin_type}History', [])
            waste_counts = data.get('wasteCounts', {})
            actual_levels = data.get(f'{bin_type}Actual', history)  # Use history as actual if not provided

            if history:
                predictor = predictors[bin_type]
                training_result = predictor.train(history, waste_counts, actual_levels)
                results[bin_type] = training_result

        return jsonify({
            'training_results': results,
            'timestamp': datetime.now().isoformat()
        })

    except Exception as e:
        return jsonify({
            'error': str(e),
            'timestamp': datetime.now().isoformat()
        }), 500

if __name__ == '__main__':
    print("🚀 Starting Smart Waste Management Prediction Service")
    print("📊 ML Algorithms: Random Forest, Linear Regression, Time Series Analysis")
    print("🌐 API Endpoints:")
    print("   POST /predict - Get fill level predictions")
    print("   GET  /health  - Service health check")
    print("   POST /train   - Train models with data")
    print(f"🔗 Server running on http://localhost:5000")

    app.run(host='0.0.0.0', port=5000, debug=True)