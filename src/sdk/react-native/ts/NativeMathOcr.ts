import type { TurboModule } from 'react-native';
import { TurboModuleRegistry } from 'react-native';

export interface Spec extends TurboModule {
  scanMath(labels: Object): Promise<Array<{ latex: string; edited: boolean }>>;
  readMath(uri: string): Promise<string>;
}

export default TurboModuleRegistry.getEnforcing<Spec>('MathOcr');
