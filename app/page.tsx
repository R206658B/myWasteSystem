'use client';

import { useEffect, useState } from 'react';
import { useRouter } from 'next/navigation';
import { useWasteData } from '@/hooks/use-waste-data';
import { DashboardHeader, DashboardNav } from '@/components/dashboard/header';
import { BinStatusCard } from '@/components/dashboard/bin-status-card';
import { DeviceStatusCard } from '@/components/dashboard/device-status';
import { StatsOverview, WasteDistribution } from '@/components/dashboard/stats-overview';
import { WasteChart } from '@/components/dashboard/waste-chart';
import { PredictionChart } from '@/components/dashboard/prediction-chart';
import { AlertsPanel } from '@/components/dashboard/alerts-panel';
import { CircuitDiagram } from '@/components/dashboard/circuit-diagram';
import { Card, CardContent } from '@/components/ui/card';

function LoadingState() {
  return (
    <div className="min-h-screen bg-background">
      <DashboardHeader />
      <DashboardNav />
      <main className="container mx-auto px-4 py-6">
        <div className="flex items-center justify-center min-h-[400px]">
          <div className="flex flex-col items-center gap-4">
            <div className="h-12 w-12 rounded-full border-4 border-primary border-t-transparent animate-spin" />
            <p className="text-muted-foreground">Loading dashboard data...</p>
          </div>
        </div>
      </main>
    </div>
  );
}

function ErrorState({ error, onRetry }: { error: Error; onRetry: () => void }) {
  return (
    <div className="min-h-screen bg-background">
      <DashboardHeader />
      <DashboardNav />
      <main className="container mx-auto px-4 py-6">
        <div className="flex items-center justify-center min-h-[400px]">
          <Card className="max-w-md w-full border-chart-4/30">
            <CardContent className="p-6 text-center">
              <svg className="h-12 w-12 mx-auto text-chart-4 mb-4" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="2">
                <circle cx="12" cy="12" r="10" />
                <line x1="12" y1="8" x2="12" y2="12" />
                <line x1="12" y1="16" x2="12.01" y2="16" />
              </svg>
              <h2 className="text-lg font-semibold text-foreground mb-2">Failed to Load Data</h2>
              <p className="text-sm text-muted-foreground mb-4">{error.message}</p>
              <button
                onClick={onRetry}
                className="px-4 py-2 bg-primary text-primary-foreground rounded-lg text-sm font-medium hover:bg-primary/90 transition-colors"
              >
                Try Again
              </button>
            </CardContent>
          </Card>
        </div>
      </main>
    </div>
  );
}

export default function DashboardPage() {
  const router = useRouter();
  const [isAuthenticated, setIsAuthenticated] = useState(false);
  const [isCheckingAuth, setIsCheckingAuth] = useState(true);
  const { data, isLoading, isError, error, refresh } = useWasteData();

  useEffect(() => {
    // Check if user is authenticated
    const checkAuth = () => {
      const token = localStorage.getItem('authToken');
      console.log('[PAGE] Auth check - Token present:', !!token);
      
      if (!token) {
        console.log('[PAGE] No token found, redirecting to login');
        router.push('/login');
      } else {
        console.log('[PAGE] Token found, allowing access');
        setIsAuthenticated(true);
      }
      setIsCheckingAuth(false);
    };

    checkAuth();
  }, [router]);

  if (isCheckingAuth) {
    return <LoadingState />;
  }

  if (!isAuthenticated) {
    return <LoadingState />;
  }

  if (isLoading) {
    return <LoadingState />;
  }

  if (isError || !data) {
    return <ErrorState error={error || new Error('Unknown error')} onRetry={() => refresh()} />;
  }

  const { bins, device, stats, alerts, charts } = data;

  return (
    <div className="min-h-screen bg-background">
      <DashboardHeader onRefresh={refresh} />
      <DashboardNav />
      
      <main className="container mx-auto px-4 py-6 space-y-6">
        {/* Stats Overview */}
        <section id="overview" className="scroll-mt-20">
          <StatsOverview stats={stats} />
        </section>

        {/* Main Content Grid */}
        <div className="grid grid-cols-1 lg:grid-cols-3 gap-6">
          {/* Bin Status Cards */}
          <div className="lg:col-span-2 space-y-6">
            <section id="devices" className="scroll-mt-20">
              <h2 className="text-lg font-semibold text-foreground mb-4">Bin Status</h2>
              <div className="grid grid-cols-1 md:grid-cols-3 gap-4">
                {bins.map((bin) => (
                  <BinStatusCard key={bin.type} bin={bin} />
                ))}
              </div>
            </section>

            {/* Predictions */}
            <section id="analytics" className="scroll-mt-20">
              <h2 className="text-lg font-semibold text-foreground mb-4">Fill Level Predictions</h2>
              <PredictionChart bins={bins} />
            </section>

            {/* Charts */}
            <section className="grid grid-cols-1 md:grid-cols-2 gap-4">
              <WasteChart 
                data={charts.weekly} 
                title="Weekly Waste Collection" 
                chartType="area"
              />
              <WasteChart 
                data={charts.hourly} 
                title="Today's Activity" 
                chartType="bar"
              />
            </section>
          </div>

          {/* Sidebar */}
          <div className="space-y-6">
            <DeviceStatusCard device={device} />
            <WasteDistribution stats={stats} />
            <section id="alerts" className="scroll-mt-20">
              <AlertsPanel alerts={alerts} />
            </section>
          </div>
        </div>

        {/* System Architecture */}
        <section>
          <h2 className="text-lg font-semibold text-foreground mb-4">System Architecture</h2>
          <CircuitDiagram />
        </section>

        {/* ESP8266 Code Info */}
        <section>
          <Card className="border-border/50">
            <CardContent className="p-6">
              <h3 className="text-lg font-semibold text-foreground mb-4">ESP8266 Firmware</h3>
              <div className="grid grid-cols-1 md:grid-cols-2 gap-6">
                <div>
                  <h4 className="text-sm font-medium text-foreground mb-2">Hardware Components</h4>
                  <ul className="space-y-1 text-sm text-muted-foreground">
                    <li className="flex items-center gap-2">
                      <span className="h-1.5 w-1.5 rounded-full bg-chart-1" />
                      Servo Motor (SG90) - Lid control
                    </li>
                    <li className="flex items-center gap-2">
                      <span className="h-1.5 w-1.5 rounded-full bg-chart-2" />
                      Ultrasonic Sensor (HC-SR04) - Object detection
                    </li>
                    <li className="flex items-center gap-2">
                      <span className="h-1.5 w-1.5 rounded-full bg-chart-3" />
                      IR Sensors (x3) - Fill level monitoring
                    </li>
                    <li className="flex items-center gap-2">
                      <span className="h-1.5 w-1.5 rounded-full bg-chart-2" />
                      Moisture Sensor - Wet/Dry classification
                    </li>
                    <li className="flex items-center gap-2">
                      <span className="h-1.5 w-1.5 rounded-full bg-chart-3" />
                      Inductive Sensor - Metal detection
                    </li>
                    <li className="flex items-center gap-2">
                      <span className="h-1.5 w-1.5 rounded-full bg-chart-1" />
                      Stepper Motor (28BYJ-48) + ULN2003 - Segregation rotation
                    </li>
                  </ul>
                </div>
              </div>
            </CardContent>
          </Card>
        </section>

        {/* Footer */}
        <footer className="border-t border-border/50 pt-6 pb-8">
          <div className="flex flex-col md:flex-row items-center justify-between gap-4 text-sm text-muted-foreground">
            <p>Smart Waste Management System</p>
            <p>@2026 Charles Mupemhi</p>
          </div>
        </footer>
      </main>
    </div>
  );
}
