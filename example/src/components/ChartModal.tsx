import { Modal, type ModalProps } from 'react-native';
import { SafeAreaProvider } from 'react-native-safe-area-context';

// Each native modal has its own window and cannot rely on the chart's insets.
export function ChartModal({ children, ...props }: ModalProps) {
  return (
    <Modal supportedOrientations={['portrait', 'landscape']} {...props}>
      <SafeAreaProvider>{children}</SafeAreaProvider>
    </Modal>
  );
}
