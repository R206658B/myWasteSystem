#!/usr/bin/env python3
"""
ESP8266 Integration Demo - Smart Waste Management
Demonstrates how the ESP8266 sends data to the Python prediction service
"""

import requests
import json
import time
from datetime import datetime

def simulate_esp8266_data():
    """Simulate the data that ESP8266 would send to the prediction service"""

    # Simulate historical sensor readings (last 10 readings)
    dry_history = [25.5, 28.3, 32.1, 29.8, 35.2, 38.7, 42.1, 39.5, 45.8, 48.2]
    wet_history = [15.2, 18.9, 22.4, 19.7, 25.1, 28.6, 31.9, 29.3, 34.8, 37.2]
    metal_history = [5.1, 7.8, 9.2, 8.5, 12.3, 14.7, 16.8, 15.2, 18.9, 21.1]

    # Current waste counts
    waste_counts = {
        "dry": 45,
        "wet": 32,
        "metal": 12,
        "total": 89
    }

    return {
        "deviceId": "esp8266_001",
        "timestamp": int(time.time()),
        "dryHistory": dry_history,
        "wetHistory": wet_history,
        "metalHistory": metal_history,
        "currentWasteCount": waste_counts
    }

def test_api_integration():
    """Test the complete API integration"""

    print("🔗 ESP8266 Integration Demo")
    print("=" * 50)

    # Prepare data like ESP8266 would send
    payload = simulate_esp8266_data()

    print("📤 Sending data to prediction service...")
    print(f"Device ID: {payload['deviceId']}")
    print(f"Dry history: {payload['dryHistory']}")
    print(f"Wet history: {payload['wetHistory']}")
    print(f"Metal history: {payload['metalHistory']}")
    print(f"Waste counts: {payload['currentWasteCount']}")
    print()

    try:
        # Send POST request to prediction endpoint
        response = requests.post(
            "http://localhost:5000/predict",
            json=payload,
            headers={"Content-Type": "application/json"},
            timeout=10
        )

        if response.status_code == 200:
            result = response.json()
            print("✅ Prediction received successfully!")
            print(f"Server time: {result['server_time']}")
            print()

            # Display predictions for each bin
            for bin_type, prediction in result['predictions'].items():
                print(f"🗂️  {bin_type.upper()} BIN:")
                print(f"   Predicted level: {prediction['prediction']}%")
                print(f"   Method: {prediction['method']}")
                print(f"   Confidence: {prediction['confidence']}")
                if 'features_used' in prediction:
                    print(f"   Features used: {prediction['features_used']}")
                if f'{bin_type}_training' in result['predictions']:
                    training = result['predictions'][f'{bin_type}_training']
                    print(f"   Training status: {training['status']}")
                    if training['status'] == 'trained':
                        print(f"   Training MAE: {training['mae']:.2f}")
                        print(f"   Training RMSE: {training['rmse']:.2f}")
                print()

        else:
            print(f"❌ API Error: {response.status_code}")
            print(response.text)

    except requests.exceptions.ConnectionError:
        print("❌ Connection Error: Is the prediction service running?")
        print("   Start it with: ./start_prediction_service.sh")
    except Exception as e:
        print(f"❌ Error: {str(e)}")

def test_health_check():
    """Test the health check endpoint"""
    print("🏥 Health Check Test")
    print("-" * 30)

    try:
        response = requests.get("http://localhost:5000/health", timeout=5)

        if response.status_code == 200:
            health = response.json()
            print("✅ Service is healthy!")
            print(f"Status: {health['status']}")
            print(f"Models trained: {health['models']}")
            print(f"Timestamp: {health['timestamp']}")
        else:
            print(f"❌ Health check failed: {response.status_code}")

    except requests.exceptions.ConnectionError:
        print("❌ Cannot connect to service. Is it running?")
    except Exception as e:
        print(f"❌ Error: {str(e)}")

if __name__ == "__main__":
    print("ESP8266 Integration Demo for Smart Waste Management")
    print("=" * 60)

    # Test health check first
    test_health_check()
    print()

    # Test prediction API
    test_api_integration()

    print()
    print("🎉 Demo completed!")
    print("💡 Your ESP8266 can now send similar data to get AI-powered predictions!")