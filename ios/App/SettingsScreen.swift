import CoreAudioKit
import CoreBluetooth
import UIKit

/// The settings: which MIDI keyboards are connected, and the way to pair one over Bluetooth. The sound stays on, to try them.
final class SettingsScreen: UITableViewController {
    private let session: Session

    init(_ session: Session) {
        self.session = session
        super.init(style: .insetGrouped)
        title = "Settings"
        navigationItem.rightBarButtonItem = UIBarButtonItem(barButtonSystemItem: .done, target: self, action: #selector(close))
        session.devicesChanged = { [weak self] in self?.tableView.reloadData() }
    }

    required init?(coder: NSCoder) { fatalError("made in code") }

    @objc private func close() { dismiss(animated: true) }

    override func numberOfSections(in _: UITableView) -> Int { 2 }
    override func tableView(_: UITableView, numberOfRowsInSection section: Int) -> Int { section == 0 ? max(1, session.devices.count) : 1 }
    override func tableView(_: UITableView, titleForHeaderInSection section: Int) -> String? { section == 0 ? "Connected Keyboards" : "Bluetooth" }

    override func tableView(_: UITableView, titleForFooterInSection section: Int) -> String? {
        section == 0 ? "A USB keyboard connects by itself when it is plugged in." : "Switch the keyboard on and put it in pairing mode first. MIDI keyboards are paired here, not in the Settings app."
    }

    override func tableView(_: UITableView, cellForRowAt path: IndexPath) -> UITableViewCell {
        let cell = UITableViewCell()
        var content = UIListContentConfiguration.valueCell()
        if path.section == 1 {
            content.text = "Pair a Bluetooth Keyboard"
            content.image = UIImage(systemName: "dot.radiowaves.left.and.right")
            cell.accessoryType = .disclosureIndicator
        } else if session.devices.isEmpty {
            content.text = "None"
            content.textProperties.color = .secondaryLabel
            cell.selectionStyle = .none
        } else {
            let device = session.devices[path.row]
            content.text = device.name
            content.secondaryText = device.bluetooth ? "Bluetooth" : nil
            content.image = UIImage(systemName: "pianokeys")
            cell.selectionStyle = .none
        }
        cell.contentConfiguration = content
        return cell
    }

    override func tableView(_ table: UITableView, didSelectRowAt path: IndexPath) {
        table.deselectRow(at: path, animated: true)
        guard path.section == 1 else { return }
        if [.denied, .restricted].contains(CBManager.authorization) { return askForBluetooth() }
        navigationController?.pushViewController(CABTMIDICentralViewController(), animated: true)      // Apple's own list: finds, pairs and remembers
    }

    private func askForBluetooth() {
        let alert = UIAlertController(title: "Bluetooth Is Off for D11", message: "Allow it in Settings to find keyboards.", preferredStyle: .alert)
        alert.addAction(UIAlertAction(title: "Cancel", style: .cancel))
        alert.addAction(UIAlertAction(title: "Settings", style: .default) { _ in UIApplication.shared.open(URL(string: UIApplication.openSettingsURLString)!) })
        present(alert, animated: true)
    }
}
