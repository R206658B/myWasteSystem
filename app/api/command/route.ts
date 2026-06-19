import { NextResponse } from 'next/server'
import { promises as fs } from 'fs'
import path from 'path'

export const runtime = 'nodejs'

const COMMANDS_FILE = path.join(process.cwd(), 'json_file', 'commands.json')

async function readCommands() {
  try {
    const raw = await fs.readFile(COMMANDS_FILE, 'utf8')
    return JSON.parse(raw)
  } catch (err) {
    return {}
  }
}

async function writeCommands(obj: any) {
  await fs.mkdir(path.dirname(COMMANDS_FILE), { recursive: true })
  await fs.writeFile(COMMANDS_FILE, JSON.stringify(obj, null, 2), 'utf8')
}

export async function POST(request: Request) {
  try {
    const body = await request.json()
    const deviceId = body.deviceId
    const cmd = body.cmd
    if (!deviceId || !cmd) return NextResponse.json({ error: 'deviceId and cmd required' }, { status: 400 })

    const commands = await readCommands()
    commands[deviceId] = cmd
    await writeCommands(commands)

    return NextResponse.json({ status: 'ok', deviceId, cmd })
  } catch (err: any) {
    return NextResponse.json({ error: err.message || String(err) }, { status: 500 })
  }
}
