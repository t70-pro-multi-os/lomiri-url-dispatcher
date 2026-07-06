import QtQuick 2.4
import Lomiri.Components 1.3
import Lomiri.Components.ListItems 1.3

MainView {
	applicationName: "lomiri-url-dispatcher-gui"

	Component.onCompleted: i18n.domain = "lomiri-url-dispatcher"

	Page {
		header: PageHeader {
			title: i18n.tr("URL Dispatcher GUI")
			flickable: flickme
		}

		Flickable {
			id: flickme
			anchors.fill: parent

			Column {
				anchors.fill: parent

				ListItem {
					contentItem.anchors {
						leftMargin: units.gu(2)
						rightMargin: units.gu(2)
						topMargin: units.gu(1)
						bottomMargin: units.gu(1)
					}

					TextField {
						id: textbox
						anchors.fill: parent
						placeholderText: i18n.tr("URL (e.g. 'https://example.com')")
					}
				}

				ListItem {
					contentItem.anchors {
						leftMargin: units.gu(2)
						rightMargin: units.gu(2)
						topMargin: units.gu(1)
						bottomMargin: units.gu(1)
					}

					Button {
						anchors.fill: parent
						text: i18n.tr("Send URL")
						onClicked: {
							console.log("Sending URL: " + textbox.text)
							Qt.openUrlExternally(textbox.text)
						}
					}
				}
			}
		}

	}

}
