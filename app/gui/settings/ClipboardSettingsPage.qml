pragma ComponentBehavior: Bound
import QtQuick 2.9
import QtQuick.Controls
import "."
import "../theme"
import StreamingPreferences 1.0

// 「剪切板同步」——设备与串流主机之间的剪切板与文件交换能力。
// 总开关决定新会话是否启动剪切板助手进程；文本/图片/文件按类型过滤，
// 双向生效。文件交换卡片控制 MoonlightExchange 共享文件夹的探测与挂载。
// 所有更改在下一次串流时生效。
Column {
    id: clipboardPage

    width: parent ? parent.width : 0
    spacing: Theme.spaceLg

    SettingsCard {
        searchCategory: "clipboard"
        title: qsTr("Clipboard Sync")
        subtitle: qsTr("Share the clipboard between this device and the streaming host. Changes apply to the next stream.")

        ToggleRow {
            title: qsTr("Enable clipboard sync")
            searchKeywords: "clipboard sync copy paste"
            description: qsTr("Turns all clipboard sharing with the host on or off.")
            checked: StreamingPreferences.enableClipboardSync
            onToggled: function(value) { StreamingPreferences.enableClipboardSync = value }
        }

        ToggleRow {
            title: qsTr("Sync text")
            searchKeywords: "clipboard text"
            description: qsTr("Copy and paste plain text between this device and the host.")
            controlEnabled: StreamingPreferences.enableClipboardSync
            checked: StreamingPreferences.clipboardSyncText
            onToggled: function(value) { StreamingPreferences.clipboardSyncText = value }
        }

        ToggleRow {
            title: qsTr("Sync images")
            searchKeywords: "clipboard image picture screenshot"
            description: qsTr("Copy and paste images and screenshots between this device and the host.")
            controlEnabled: StreamingPreferences.enableClipboardSync
            checked: StreamingPreferences.clipboardSyncImage
            onToggled: function(value) { StreamingPreferences.clipboardSyncImage = value }
        }

        ToggleRow {
            title: qsTr("Sync files")
            searchKeywords: "clipboard file"
            description: qsTr("Copy a file on one machine and paste it on the other. Files transfer through the host blob store.")
            controlEnabled: StreamingPreferences.enableClipboardSync
            checked: StreamingPreferences.clipboardSyncFile
            onToggled: function(value) { StreamingPreferences.clipboardSyncFile = value }
        }
    }

    SettingsCard {
        searchCategory: "clipboard"
        title: qsTr("File Exchange")
        subtitle: qsTr("The MoonlightExchange folder shared with the host. It is probed when a stream starts and mounted on this device for bulk file transfer.")

        ToggleRow {
            title: qsTr("Enable file exchange")
            searchKeywords: "file exchange moonlightexchange mount share folder"
            description: qsTr("Show the shared exchange folder status and mount it during streaming.")
            checked: StreamingPreferences.enableFileMapping
            onToggled: function(value) { StreamingPreferences.enableFileMapping = value }
        }
    }
}
