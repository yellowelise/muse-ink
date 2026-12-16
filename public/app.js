const el = (id) => document.getElementById(id)
const form = el('editor'),
  f = form.elements
let state,
  timeout,
  loading = false
function toast(text) {
  el('toast').textContent = text
  el('toast').hidden = false
  clearTimeout(timeout)
  timeout = setTimeout(() => (el('toast').hidden = true), 5500)
}
function loggedOut() {
  state = null
  el('desk').hidden = el('exit').hidden = true
  el('login').hidden = false
  el('status').textContent = 'M5PAPER / 01'
}
async function request(path, data = {}) {
  const res = await fetch('/api/' + path, {
    method: 'POST',
    headers: { 'Content-Type': 'application/json' },
    body: JSON.stringify(data),
  })
  const json = await res.json()
  if (res.status === 401) {
    loggedOut()
    return null
  }
  if (!res.ok) throw Error(json.error)
  return json
}
function mode() {
  const m = f.mode.value
  el('bodyLabel').hidden = !['note', 'home'].includes(m)
  el('timerLabel').hidden = m !== 'focus'
  el('listLabel').hidden = !['list', 'ask'].includes(m)
  el('moodLabel').hidden = m !== 'home'
  f.items.required = !el('listLabel').hidden
  f.minutes.disabled = el('timerLabel').hidden
}
function show(data) {
  if (!data) return
  const p = data.page,
    m = data.metrics
  el('desk').hidden = el('exit').hidden = false
  el('login').hidden = true
  el('status').textContent = data.now - data.last < 55 ? '● ONLINE' : '○ OFFLINE'
  el('device').textContent = data.mac.match(/../g).join(':')
  el('muse').textContent = m.muse ? 'Muse connesso' : 'Muse non connesso'
  el('ack').textContent = m.shown === data.rev ? 'Sul Paper' : 'In attesa del Paper'
  el('metrics').textContent = [
    m.temp != null ? m.temp.toFixed(1) + ' °C' : '',
    m.humidity != null ? Math.round(m.humidity) + '% UR' : '',
    m.rssi ? m.rssi + ' dBm' : '',
  ]
    .filter(Boolean)
    .join(' · ')
  if (state?.rev === data.rev && p.mode !== 'focus') {
    state = data
    return
  }
  state = data
  const v = el('preview')
  v.replaceChildren()
  if (p.mode === 'home') {
    const img = new Image()
    img.src = '/room.svg'
    img.alt = 'Ink'
    v.append(img)
  }
  const title = document.createElement('b')
  title.textContent = p.title
  v.append(title)
  if (p.items)
    p.items.forEach((s, i) =>
      v.append(
        (p.mode === 'ask' ? (p.answer === i + 1 ? '◉ ' : '○ ') : p.done & (1 << i) ? '☑ ' : '☐ ') + s + '\n',
      ),
    )
  else if (p.mode === 'focus') v.append(Math.max(0, Math.ceil((p.until - data.now) / 60)) + ' min')
  else v.append(p.text)
  el('history').replaceChildren()
  for (const entry of data.history) {
    const button = document.createElement('button'),
      time = document.createElement('small')
    time.textContent = new Date(entry.at * 1000).toLocaleString('it-IT', {
      dateStyle: 'short',
      timeStyle: 'short',
    })
    button.append(entry.page.title, time)
    button.onclick = () => {
      const a = entry.page
      f.mode.value = a.mode
      f.title.value = a.title
      f.text.value = a.text
      f.items.value = a.items?.join('\n') || ''
      f.mood.value = a.mood
      f.minutes.value = a.minutes || 25
      mode()
      f.title.focus()
    }
    el('history').append(button)
  }
}
async function refresh() {
  if (loading) return
  loading = true
  try {
    const data = await request('state')
    if (data && (!state || data.rev >= state.rev)) show(data)
  } catch (e) {
    if (!state) loggedOut()
    el('status').textContent = 'Connessione assente'
    toast(e.message)
  } finally {
    loading = false
  }
}
el('connect').onsubmit = async (e) => {
  e.preventDefault()
  try {
    await request('pair', Object.fromEntries(new FormData(e.target)))
    e.target.reset()
    await refresh()
  } catch (e) {
    toast(e.message)
  }
}
el('wifi').onsubmit = async (e) => {
  e.preventDefault()
  if (!navigator.serial) return toast('Web Serial richiede Chrome o Edge su computer.')
  let port
  try {
    port = await navigator.serial.requestPort({
      filters: [{ usbVendorId: 0x10c4, usbProductId: 0xea60 }, { usbVendorId: 0x1a86 }],
    })
    await port.open({ baudRate: 115200 })
    await port.setSignals({ dataTerminalReady: false, requestToSend: false })
    await new Promise((r) => setTimeout(r, 5000))
    const { ssid, wifiPassword } = Object.fromEntries(new FormData(e.target))
    const w = port.writable.getWriter()
    try {
      await w.write(
        new TextEncoder().encode('\n>ink_wifi=' + JSON.stringify({ ssid, password: wifiPassword }) + '\n'),
      )
    } finally {
      w.releaseLock()
    }
    e.target.reset()
    toast('Configurazione inviata. Controlla la rete sul Paper.')
  } catch (e) {
    toast(e.message)
  } finally {
    if (port?.readable) await port.close()
  }
}
f.mode.onchange = mode
form.onsubmit = async (e) => {
  e.preventDefault()
  const page = {
    mode: f.mode.value,
    title: f.title.value,
    text: el('bodyLabel').hidden ? '' : f.text.value,
    minutes: +f.minutes.value,
    mood: f.mood.value,
    items: f.items.value
      .split('\n')
      .map((s) => s.trim())
      .filter(Boolean),
  }
  if (
    !el('listLabel').hidden &&
    (page.items.length > 5 || !page.items.length || page.items.some((x) => x.length > 36))
  )
    return toast('Inserisci da 1 a 5 voci di massimo 36 caratteri.')
  try {
    show(await request('show', { rev: state.rev, page }))
    if (state) toast('Pagina salvata. Il Paper la riceverà alla prossima sincronizzazione.')
  } catch (e) {
    toast(e.message)
    await refresh()
  }
}
el('exit').onclick = async () => {
  try {
    await request('logout')
    location.reload()
  } catch (e) {
    toast(e.message)
  }
}
refresh()
setInterval(() => {
  if (state && !document.hidden) refresh()
}, 7000)
