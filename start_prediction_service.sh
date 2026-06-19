#!/bin/bash
# Smart Waste Management - Prediction Service Startup Script

echo "🚀 Starting Smart Waste Management Prediction Service..."
echo "📊 ML Algorithms: Random Forest, Linear Regression, Time Series Analysis"
echo "🌐 API Endpoints:"
echo "   POST /predict - Get fill level predictions"
echo "   GET  /health  - Service health check"
echo "   POST /train   - Train models with data"
echo "🔗 Server will run on http://localhost:5000"
echo ""

# Check if virtual environment exists
if [ ! -d ".venv" ]; then
    echo "❌ Virtual environment not found. Creating one..."
    python3 -m venv .venv
    if [ $? -ne 0 ]; then
        echo "❌ Failed to create virtual environment."
        exit 1
    fi
fi

# Activate virtual environment
echo "🔧 Activating virtual environment..."
source .venv/bin/activate

# Check if required packages are installed
python3 -c "import flask, numpy, sklearn, joblib" 2>/dev/null
if [ $? -ne 0 ]; then
    echo "❌ Required Python packages are not installed."
    echo "📦 Installing required packages..."
    pip install -r requirements.txt
    if [ $? -ne 0 ]; then
        echo "❌ Failed to install required packages."
        exit 1
    fi
fi

echo "✅ All dependencies are available."
echo "🌟 Starting the prediction service..."
echo ""

# Start the service
python3 prediction_service.py