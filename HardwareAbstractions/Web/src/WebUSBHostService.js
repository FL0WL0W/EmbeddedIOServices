/**
 * Generic browser USB host. All USB operations complete through the C++
 * WebUSBHostService callback table. The host performs device selection, interface
 * claiming and WebUSB transfers; device protocol and scheduling live in C++.
 */
export default class WebUSBHostService {
    #device
    #selection
    #pending = new Set()

    constructor(complete) { this.complete = complete }

    Ready() { return Boolean(this.#device?.opened) }

    SelectDevice(vendorId, productId) {
        if (!this.#selection) {
            this.#selection = (async () => {
                if (!globalThis.navigator?.usb) throw new Error('WebUSB is not supported in this browser.')
                const filter = { vendorId, productId }
                const devices = (await navigator.usb.getDevices()).filter(device =>
                    device.vendorId === vendorId && device.productId === productId)
                return devices.length === 1 ? devices[0] : navigator.usb.requestDevice({ filters: [filter] })
            })()
            // Device selection may start before WebAssembly finishes loading.
            this.#selection.catch(() => {})
        }
        return this.#selection
    }

    #run(id, operation) {
        const pending = Promise.resolve().then(operation).then(
            result => this.complete(id, result),
            error => this.complete(id, { error: error.message ?? String(error) }))
        this.#pending.add(pending)
        pending.then(() => this.#pending.delete(pending), () => this.#pending.delete(pending))
    }

    Open(id, vendorId, productId, interfaceClass) {
        this.#run(id, async () => {
            const device = await this.SelectDevice(vendorId, productId)
            this.#selection = undefined
            this.#device = device
            try {
                await device.open()
                if (!device.configuration) await device.selectConfiguration(1)
                const iface = device.configuration.interfaces.find(entry =>
                    entry.alternate.interfaceClass === interfaceClass &&
                    entry.alternate.endpoints.some(endpoint => endpoint.type === 'bulk' && endpoint.direction === 'in') &&
                    entry.alternate.endpoints.some(endpoint => endpoint.type === 'bulk' && endpoint.direction === 'out'))
                if (!iface) throw new Error('No matching USB bulk interface found.')
                const input = iface.alternate.endpoints.find(endpoint => endpoint.type === 'bulk' && endpoint.direction === 'in')
                const output = iface.alternate.endpoints.find(endpoint => endpoint.type === 'bulk' && endpoint.direction === 'out')
                await device.claimInterface(iface.interfaceNumber)
                return { interface: { number: iface.interfaceNumber, inputEndpoint: input.endpointNumber,
                    inputPacketSize: input.packetSize, outputEndpoint: output.endpointNumber } }
            } catch (error) {
                await device.close().catch(() => {})
                this.#device = undefined
                throw error
            }
        })
    }

    async #input(transfer) {
        const result = await transfer
        if (result.status !== 'ok') throw new Error('USB receive failed: ' + result.status)
        const data = result.data
            ? new Uint8Array(result.data.buffer, result.data.byteOffset, result.data.byteLength)
            : new Uint8Array()
        return { data, transferred: data.length }
    }

    async #output(transfer) {
        const result = await transfer
        if (result.status !== 'ok') throw new Error('USB transmit failed: ' + result.status)
        return { transferred: result.bytesWritten }
    }

    ControlIn(id, setup, length) {
        this.#run(id, () => this.#input(this.#device.controlTransferIn(setup, length)))
    }
    ControlOut(id, setup, bytes) {
        const data = bytes.slice()
        this.#run(id, () => this.#output(this.#device.controlTransferOut(setup, data)))
    }
    BulkIn(id, endpoint, length) {
        this.#run(id, () => this.#input(this.#device.transferIn(endpoint, length)))
    }
    BulkOut(id, endpoint, bytes) {
        const data = bytes.slice()
        this.#run(id, () => this.#output(this.#device.transferOut(endpoint, data)))
    }

    async Close(id) {
        let error
        try {
            if (this.#device?.opened) await this.#device.close()
        } catch (failure) { error = failure.message ?? String(failure) }
        // Closing cancels pending reads. Complete their callbacks before C++
        // destroys the transport and its registered receive callbacks.
        await Promise.allSettled([...this.#pending])
        this.#device = undefined
        this.#selection = undefined
        this.complete(id, error ? { error } : {})
    }
}
