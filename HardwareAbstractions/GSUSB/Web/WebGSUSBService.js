import WebUSBHostService from '../../Web/src/WebUSBHostService.js'

export const gsUsbFilter = { vendorId: 0x1D50, productId: 0x606F }

export function createGSUSBService(ICommunicationService, loadModule) {
    return class CommunicationService_GSUSB extends ICommunicationService {
        protocol = 'gs_usb'
        #native
        #module
        #direct = false
        #usb
        #receiveCallback
        #connecting
        #closing

        Ready() { return Boolean(this.#native?.Ready() && !this.#closing && !this.lastError) }
        PendingWrites() { return this.#native?.PendingWrites() ?? 0 }
        Stats() { return this.#native?.Stats() ?? { sent: 0, received: 0, echoes: 0, flowControls: 0, writesCompleted: 0 } }
        async Flush() { if (this.#native) await this.#call('Flush') }

        // ISO-TP and USB can share the same C++ object when built in the
        // same WASM module. Raw frame access remains available for BAM.
        NativeTransport(module) {
            if (module !== this.#module || !this.#native) return undefined
            if (this.#direct) throw new Error('CANable is already in use.')
            this.#native.UnRegisterReceiveCallBack(this.#receiveCallback)
            this.#receiveCallback = undefined
            this.#direct = true
            return this.#native
        }
        ReleaseNativeTransport() {
            if (!this.#direct) return
            this.#direct = false
            this._ClearReceiveBuffer()
            if (this.#native) this.#attachRaw()
        }

        #attachRaw() {
            this.#receiveCallback = this.#native.RegisterReceiveCallBack(bytes => {
                try { this._ReceiveData(bytes) }
                catch (error) { this.lastError = error }
                return bytes.length
            })
        }

        #call(method, ...args) {
            return new Promise((resolve, reject) => {
                this.#native[method](...args, error => error ? reject(new Error(error)) : resolve())
            })
        }

        async Connect() {
            if (this.Ready()) return
            if (this.#connecting) return this.#connecting
            if (this.#closing) throw new Error('CANable is closing.')
            const connect = (async () => {
                if (this.#native) await this.#release()
                const host = new WebUSBHostService((id, result) => this.#usb.Complete(id, result))
                // Start the permission prompt during the user's click, even
                // if the first WASM download takes longer than the gesture.
                host.SelectDevice(gsUsbFilter.vendorId, gsUsbFilter.productId)
                const module = this.#module = await loadModule()
                this.#usb = new module.WebUSBHostService(host)
                this.#native = new module.CommunicationService_GSUSB(this.#usb)
                this.#native.SetErrorHandler(error => { this.lastError = new Error(error) })
                this.#attachRaw()
                try {
                    await this.#call('Connect')
                    this.lastError = undefined
                } catch (error) {
                    await this.#release().catch(() => {})
                    throw error
                }
            })()
            this.#connecting = connect
            try { await connect }
            finally { this.#connecting = undefined }
        }

        async Configure(bitRate, { oneShot = false, recovery = false } = {}) {
            if (!this.Ready()) throw new Error('CANable is disconnected.')
            await this.#call('Configure', bitRate, oneShot, recovery)
        }

        async StopCAN() {
            if (this.#native) await this.#call('StopCAN')
            this._ClearReceiveBuffer()
        }

        async Send(data) {
            if (!this.Ready()) throw new Error('CANable CAN channel is unavailable.')
            await this.#call('SendAsync', this._Bytes(data))
        }

        async #release() {
            if (!this.#native) return
            try { await this.#call('Close') }
            finally {
                if (this.#receiveCallback !== undefined)
                    this.#native.UnRegisterReceiveCallBack(this.#receiveCallback)
                this.#receiveCallback = undefined
                this.#native.delete()
                this.#usb.delete()
                this.#native = this.#usb = this.#module = undefined
                this.#direct = false
                this._ClearReceiveBuffer()
            }
        }

        async Close() {
            if (this.#closing) return this.#closing
            const close = (async () => {
                await this.#connecting?.catch(() => {})
                await this.#release()
            })()
            this.#closing = close
            try { await close }
            finally { this.#closing = undefined }
        }
    }
}

export function gsUsbBitTiming(module, constraints, bitRate, { recovery = false } = {}) {
    if (!Number.isInteger(bitRate) || bitRate <= 0 || bitRate > 0xFFFFFFFF)
        throw new Error('Invalid gs_usb CAN bit timing or adapter limits.')
    const result = module.GSUSBBitTiming(new Uint8Array(constraints.buffer, constraints.byteOffset, constraints.byteLength), bitRate, recovery)
    if (result.error) throw new Error(result.error)
    return result.data
}
