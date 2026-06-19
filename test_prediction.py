#!/usr/bin/env python3
"""
Test script for the Smart Waste Management Prediction Service
"""

import json
import numpy as np
from prediction_service import WasteLevelPredictor

def test_predictor():
    """Test the WasteLevelPredictor class"""
    print("🧪 Testing WasteLevelPredictor...")

    # Create a predictor
    predictor = WasteLevelPredictor('dry')

    # Test data
    historical_data = [25.5, 28.3, 32.1, 29.8, 35.2, 38.7, 42.1, 39.5, 45.8, 48.2]
    waste_counts = {'dry': 45, 'wet': 32, 'metal': 12, 'total': 89}

    print(f"📊 Historical data: {historical_data}")
    print(f"🗂️  Waste counts: {waste_counts}")

    # Test prediction before training
    print("\n🔮 Prediction before training:")
    prediction = predictor.predict(historical_data, waste_counts)
    print(json.dumps(prediction, indent=2))

    # Test training
    print("\n🎓 Training model...")
    training_result = predictor.train(historical_data, waste_counts, historical_data)
    print(json.dumps(training_result, indent=2))

    # Test prediction after training
    print("\n🔮 Prediction after training:")
    prediction = predictor.predict(historical_data, waste_counts)
    print(json.dumps(prediction, indent=2))

    print("\n✅ Test completed successfully!")

if __name__ == '__main__':
    test_predictor()