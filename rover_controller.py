import json
import socket
import tkinter as tk


UDP_PORT = 4210
SEND_EVERY_MS = 250

esp32_ip = input("Enter ESP32 IP from Serial Monitor: ").strip()
esp32_address = (esp32_ip, UDP_PORT)

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.setblocking(False)

window = tk.Tk()
window.title("Radiation Rover")
window.geometry("420x280")

active_command = None
repeat_job = None

state = tk.StringVar(value="CONNECTING")
readings = tk.StringVar(value="Pulses/s: 0     Total: 0     CPM: 0")


def send(command):
    sock.sendto(command.encode("ascii"), esp32_address)


def repeat_command():
    global repeat_job
    if active_command:
        send(active_command)
        repeat_job = window.after(SEND_EVERY_MS, repeat_command)


def start(command):
    global active_command, repeat_job
    if active_command == command:
        return
    stop()
    active_command = command
    send(command)
    repeat_job = window.after(SEND_EVERY_MS, repeat_command)


def stop():
    global active_command, repeat_job
    active_command = None
    if repeat_job:
        window.after_cancel(repeat_job)
        repeat_job = None
    send("x")


keys = {
    "w": "w", "up": "w",
    "s": "s", "down": "s",
    "a": "a", "left": "a",
    "d": "d", "right": "d",
}


def key_down(event):
    command = keys.get(event.keysym.lower())
    if command:
        start(command)


def key_up(event):
    command = keys.get(event.keysym.lower())
    if command == active_command:
        stop()


def receive_status():
    try:
        while True:
            data, _ = sock.recvfrom(512)
            message = json.loads(data.decode())
            state.set(message["state"])
            readings.set(
                f"Pulses/s: {message['pps']}     "
                f"Total: {message['total']}     "
                f"CPM: {message['cpm']}"
            )
    except BlockingIOError:
        pass
    window.after(100, receive_status)


def close():
    stop()
    sock.close()
    window.destroy()


tk.Label(window, text="Radiation Rover", font=("Arial", 24, "bold")).pack(pady=20)
tk.Label(window, textvariable=state, font=("Arial", 18, "bold"), fg="#d97706").pack()
tk.Label(window, textvariable=readings, font=("Arial", 12)).pack(pady=20)
tk.Button(
    window,
    text="STOP",
    command=stop,
    font=("Arial", 18, "bold"),
    bg="#dc2626",
    fg="white",
    width=10,
).pack(pady=10)
tk.Label(window, text="Hold W A S D or arrow keys. Release to stop.").pack()

window.bind("<KeyPress>", key_down)
window.bind("<KeyRelease>", key_up)
window.protocol("WM_DELETE_WINDOW", close)

send("x")
receive_status()
window.after(200, window.focus_force)
window.mainloop()