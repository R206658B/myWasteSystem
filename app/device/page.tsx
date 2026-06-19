"use client"
import React, { useState, useEffect } from 'react'

export default function DeviceControlPage() {
  const [deviceId, setDeviceId] = useState('WASTE_BIN_001')
  const [status, setStatus] = useState('Ready')
  const [lastCmd, setLastCmd] = useState('')
  const [loading, setLoading] = useState(false)
  const [deviceStatus, setDeviceStatus] = useState<any>(null)

  async function sendCommand(cmd: string) {
    setLoading(true)
    setStatus('Sending command...')
    try {
      const res = await fetch('/api/command', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ deviceId, cmd })
      })
      const json = await res.json()
      if (res.ok) {
        setStatus(`Command sent: ${cmd}`)
        setLastCmd(cmd)
      } else {
        setStatus(`Error: ${json.error || res.statusText}`)
      }
    } catch (err: any) {
      setStatus('Network error: ' + (err.message || String(err)))
    }
    setLoading(false)
  }

  async function fetchStatus() {
    try {
      const res = await fetch(`/api/waste-data?deviceId=${encodeURIComponent(deviceId)}&limit=1`)
      const json = await res.json()
      if (res.ok && json && json.data && json.data.length > 0) {
        setDeviceStatus(json.data[0])
      } else {
        setDeviceStatus(null)
      }
    } catch (err: any) {
      // ignore network errors for now
    }
  }

  useEffect(() => {
    // Poll status every 5s
    fetchStatus()
    const id = setInterval(fetchStatus, 5000)
    return () => clearInterval(id)
  }, [deviceId])

  return (
    <main style={{ padding: 24, fontFamily: 'Inter, system-ui, sans-serif' }}>
      <h1>Smart Waste Device Control</h1>
      <p>Send remote commands to a device. The device polls the server and executes commands.</p>

      <div style={{ marginBottom: 12 }}>
        <label style={{ display: 'block', marginBottom: 6 }}>Device ID</label>
        <input value={deviceId} onChange={e => setDeviceId(e.target.value)} style={{ padding: 8, width: 320 }} />
      </div>

      <div style={{ display: 'flex', gap: 8, marginBottom: 12 }}>
        <button disabled={loading} onClick={() => sendCommand('open_lid')} style={{ padding: '10px 16px' }}>Open Lid</button>
        <button disabled={loading} onClick={() => sendCommand('read_sensors')} style={{ padding: '10px 16px' }}>Read Sensors</button>
        <button disabled={loading} onClick={() => sendCommand('force_home')} style={{ padding: '10px 16px' }}>Home</button>
        <button disabled={loading} onClick={() => sendCommand('reset_counts')} style={{ padding: '10px 16px' }}>Reset Counters</button>
      </div>

      <div style={{ marginTop: 20, padding: 12, border: '1px solid #ddd', borderRadius: 6, maxWidth: 720 }}>
        <div style={{ display: 'flex', justifyContent: 'space-between' }}>
          <div><strong>Status:</strong> {status}</div>
          <div><strong>Last command sent:</strong> {lastCmd || '—'}</div>
        </div>

        <div style={{ marginTop: 12 }}>
          <h3>Device Live Status</h3>
          {deviceStatus ? (
            <div>
              <div><strong>State:</strong> {deviceStatus.state || deviceStatus.status?.state || '—'}</div>
              <div><strong>Last seen:</strong> {new Date(deviceStatus.timestamp || deviceStatus.time || Date.now()).toLocaleString()}</div>
              <div style={{ marginTop: 8 }}>
                <strong>Fill Levels:</strong>
                <div>Dry: {deviceStatus.fillLevels?.dry ?? '—'}%</div>
                <div>Wet: {deviceStatus.fillLevels?.wet ?? '—'}%</div>
                <div>Metal: {deviceStatus.fillLevels?.metal ?? '—'}%</div>
              </div>
              <div style={{ marginTop: 8 }}>
                <strong>Bin Alerts:</strong>
                <div>Dry: {deviceStatus.binAlerts?.dry ? 'ON' : 'OFF'}</div>
                <div>Wet: {deviceStatus.binAlerts?.wet ? 'ON' : 'OFF'}</div>
                <div>Metal: {deviceStatus.binAlerts?.metal ? 'ON' : 'OFF'}</div>
                <div>Buzzer: {deviceStatus.binAlerts?.buzzer ? 'ON' : 'OFF'}</div>
              </div>
              <div style={{ marginTop: 8 }}>
                <strong>Counts:</strong>
                <div>Dry: {deviceStatus.wasteCounts?.dry ?? 0}</div>
                <div>Wet: {deviceStatus.wasteCounts?.wet ?? 0}</div>
                <div>Metal: {deviceStatus.wasteCounts?.metal ?? 0}</div>
                <div>Total: {deviceStatus.wasteCounts?.total ?? 0}</div>
              </div>
            </div>
          ) : (
            <div>No recent data available for this device.</div>
          )}
        </div>
      </div>
    </main>
  )
}
