from setuptools import setup

package_name = 'stm32_benchmark'

setup(
    name=package_name,
    version='0.1.0',
    packages=[package_name],
    data_files=[
        ('share/ament_index/resource_index/packages', ['resource/' + package_name]),
        ('share/' + package_name, ['package.xml']),
    ],
    install_requires=['setuptools'],
    zip_safe=True,
    entry_points={'console_scripts': [
        'echo_benchmark = stm32_benchmark.echo:main',
        'plot_benchmark = stm32_benchmark.plot:main',
    ]},
)
